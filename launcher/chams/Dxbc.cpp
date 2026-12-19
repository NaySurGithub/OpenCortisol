#include "Dxbc.hpp"

#include <algorithm>
#include <bit>
#include <cctype>
#include <cmath>
#include <functional>
#include <set>

namespace cortisol::launcher::chams::dxbc {
namespace {

using Words = std::vector<std::uint32_t>;
using Operations = std::vector<Words>;
struct Chunk {
    std::string tag;
    Bytes data;
};
struct Semantic {
    std::string name;
    std::uint32_t index;
    std::uint32_t reg;
    std::size_t at;
};

std::uint32_t word(View data, std::size_t at) {
    if (at > data.size()) {
        throw std::runtime_error("DXBC offset out of bounds");
    }
    Reader reader(data.subspan(at));
    return reader.u32();
}

std::vector<Chunk> chunks(View binary) {
    Reader reader(binary);
    if (copy(reader.take(4)) != copy(bytes("DXBC"))) {
        throw std::runtime_error("expected DXBC container");
    }
    reader.take(16);
    if (reader.u32() != 1 || reader.u32() != binary.size()) {
        throw std::runtime_error("invalid DXBC header");
    }
    const auto count = reader.u32();
    if (count > reader.remaining() / 4) {
        throw std::runtime_error("invalid DXBC chunk count");
    }
    const auto header_size = 32 + 4 * count;
    std::vector<Chunk> result;
    std::vector<std::pair<std::size_t, std::size_t>> ranges;
    for (std::uint32_t i = 0; i < count; ++i) {
        const auto offset = reader.u32();
        if (offset < header_size || offset > binary.size() || (offset & 3)) {
            throw std::runtime_error("invalid DXBC chunk offset");
        }
        Reader chunk(binary.subspan(offset));
        const auto tag = chunk.take(4);
        const auto data = chunk.array();
        const auto end = static_cast<std::size_t>(offset) + 8 + data.size();
        for (const auto& range : ranges) {
            if (offset < range.second && end > range.first) {
                throw std::runtime_error("overlapping DXBC chunks");
            }
        }
        ranges.emplace_back(offset, end);
        result.push_back({std::string(reinterpret_cast<const char*>(tag.data()), 4), copy(data)});
    }
    return result;
}

const Chunk& find(const std::vector<Chunk>& parts, std::string_view tag) {
    const auto found = std::find_if(parts.begin(), parts.end(), [&](const auto& part) {
        return part.tag == tag;
    });
    if (found == parts.end()) {
        throw std::runtime_error("missing DXBC chunk: " + std::string(tag));
    }
    return *found;
}

const Chunk& code(const std::vector<Chunk>& parts) {
    for (const auto& part : parts) {
        if (part.tag == "SHDR" || part.tag == "SHEX") {
            return part;
        }
    }
    throw std::runtime_error("missing DXBC shader code");
}

Bytes container(const std::vector<Chunk>& parts) {
    Bytes payload, offsets;
    auto offset = size32(32 + 4 * parts.size());
    for (const auto& part : parts) {
        put(offsets, offset);
        append(payload, bytes(part.tag));
        array(payload, part.data);
        while (payload.size() % 4) {
            payload.push_back(0);
        }
        offset = size32(32 + 4 * parts.size() + payload.size());
    }
    Bytes result = copy(bytes("DXBC"));
    result.resize(20);
    put(result, std::uint32_t{1});
    put(result, offset);
    put(result, size32(parts.size()));
    append(result, offsets);
    append(result, payload);
    const auto digest = checksum(result);
    std::copy(digest.begin(), digest.end(), result.begin() + 4);
    return result;
}

std::vector<Semantic> signature(View binary) {
    Reader reader(binary);
    const auto count = reader.u32();
    reader.u32();
    if (count > reader.remaining() / 24) {
        throw std::runtime_error("invalid DXBC signature");
    }
    std::vector<Semantic> result;
    for (std::uint32_t i = 0; i < count; ++i) {
        const auto at = reader.position();
        const auto name = reader.u32();
        const auto index = reader.u32();
        reader.take(8);
        const auto reg = reader.u32();
        reader.take(4);
        if (name >= binary.size()) {
            throw std::runtime_error("invalid DXBC semantic name");
        }
        const auto end = std::find(binary.begin() + name, binary.end(), 0);
        if (end == binary.end()) {
            throw std::runtime_error("unterminated DXBC semantic name");
        }
        std::string text(binary.begin() + name, end);
        for (auto& ch : text) {
            ch = static_cast<char>(std::toupper(static_cast<unsigned char>(ch)));
        }
        result.push_back({std::move(text), index, reg, at});
    }
    return result;
}

std::uint32_t input(const std::vector<Semantic>& inputs, std::string_view name, std::uint32_t index = 0) {
    for (const auto& item : inputs) {
        if (item.name == name && item.index == index) {
            return item.reg;
        }
    }
    throw std::runtime_error("missing DXBC input: " + std::string(name));
}

struct Program {
    std::uint32_t version;
    Operations ops;
};
Program instructions(View binary) {
    if (binary.size() % 4) {
        throw std::runtime_error("unaligned DXBC code");
    }
    Reader reader(binary);
    Program result{reader.u32(), {}};
    if (reader.u32() != binary.size() / 4) {
        throw std::runtime_error("shader token length mismatch");
    }
    while (reader.remaining()) {
        const auto token = word(binary, reader.position());
        const auto opcode = token & 0x7ff;
        const auto length = opcode == 53 ? word(binary, reader.position() + 4) : ((token >> 24) & 0x7f);
        if (!length || length > reader.remaining() / 4) {
            throw std::runtime_error("invalid shader instruction");
        }
        Words op;
        for (std::uint32_t i = 0; i < length; ++i) {
            op.push_back(reader.u32());
        }
        result.ops.push_back(std::move(op));
    }
    return result;
}

std::uint32_t opcode(const Words& op) {
    return op.at(0) & 0x7ff;
}
bool declaration(const Words& op) {
    return opcode(op) >= 88 && opcode(op) <= 106;
}
std::uint32_t temps(const Operations& ops) {
    for (const auto& op : ops) {
        if (opcode(op) == 104) {
            if (op.size() != 2 || op[1] > 4096) {
                throw std::runtime_error("invalid DXBC temporary count");
            }
            return op[1];
        }
    }
    return 0;
}

using Rewrite = std::function<void(Words&, std::size_t, std::uint32_t, const std::vector<std::size_t>&)>;
std::size_t operand(Words& words, std::size_t at, const Rewrite& rewrite, unsigned depth = 0) {
    if (depth > 16) {
        throw std::runtime_error("DXBC operand nesting exceeds limit");
    }
    const auto old_size = words.size();
    const auto begin = at;
    const auto token = words.at(at++);
    const auto kind = (token >> 12) & 0xff;
    const auto dimensions = (token >> 20) & 3;
    auto extended = token >> 31;
    while (extended) {
        extended = words.at(at++) >> 31;
    }
    if (kind == 4 || kind == 5) {
        at += ((token & 3) == 2 ? 4 : 1) * (kind == 5 ? 2 : 1);
        if (at > words.size()) {
            throw std::runtime_error("truncated DXBC immediate");
        }
        return at;
    }
    std::vector<std::size_t> indices;
    for (std::uint32_t dim = 0; dim < dimensions; ++dim) {
        const auto representation = (token >> (22 + dim * 3)) & 7;
        if (representation == 0 || representation == 3) {
            indices.push_back(at);
            ++at;
        } else if (representation == 1 || representation == 4) {
            indices.push_back(at);
            at += 2;
        }
        if (at > words.size()) {
            throw std::runtime_error("truncated DXBC operand");
        }
        if (representation >= 2 && representation <= 4) {
            at = operand(words, at, rewrite, depth + 1);
        } else if (representation > 1) {
            throw std::runtime_error("unsupported DXBC index representation");
        }
    }
    rewrite(words, begin, kind, indices);
    return at - (old_size - words.size());
}

Words remap(Words words, const Rewrite& rewrite) {
    std::size_t at = 1;
    auto extended = words.at(0) >> 31;
    while (extended) {
        extended = words.at(at++) >> 31;
    }
    while (at < words.size()) {
        at = operand(words, at, rewrite);
    }
    if (at != words.size() || words.size() > 127) {
        throw std::runtime_error("shader operand length mismatch");
    }
    words[0] = (words[0] & ~(0x7fU << 24)) | (size32(words.size()) << 24);
    return words;
}

Operations prefix(std::uint32_t reg, std::uint32_t condition, std::uint32_t buffer, std::uint32_t index) {
    return {
        {0x06000036, 0x001000f2, reg, 0x00208e46, buffer, index},
        {0x07000031, 0x00100012, condition, 0x00100ff6, reg, 0x00004001, 0xc47fe000},
        {0x0304001f, 0x00100006, condition},
        {0x05000036, 0x00100082, reg, 0x00004001, 0},
        {0x07000038, 0x00100012, reg, 0x00100006, reg, 0x00004001, 0x3f000000},
        {0x0500001a, 0x00100012, reg, 0x00100006, reg},
        {0x07000038, 0x00100012, reg, 0x00100006, reg, 0x00004001, 0x40000000},
        {0x01000015},
    };
}

Bytes encode(std::uint32_t version, const Operations& ops) {
    Bytes result;
    std::size_t count = 2;
    for (const auto& op : ops) {
        count += op.size();
    }
    put(result, version);
    put(result, size32(count));
    for (const auto& op : ops) {
        for (const auto value : op) {
            put(result, value);
        }
    }
    return result;
}

void redirect_overlay(Words& words, std::size_t begin, std::uint32_t kind, const std::vector<std::size_t>& indices,
                      std::uint32_t buffer, std::uint32_t index, std::uint32_t reg) {
    if (kind == 8 && indices.size() == 2 && words.at(indices[0]) == buffer && words.at(indices[1]) == index) {
        words.at(begin) = (words.at(begin) & ~((0xffU << 12) | (3U << 20))) | (1U << 20);
        words.at(indices[0]) = reg;
        words.erase(words.begin() + indices[1]);
    }
}
}

// DXBC uses MD5 compression with different padding. MIT attribution: LICENSE.dxbc.
std::array<std::uint8_t, 16> checksum(View binary) {
    if (binary.size() < 20 || binary.size() > 128 * 1024 * 1024) {
        throw std::runtime_error("invalid DXBC checksum input size");
    }
    const auto data = binary.subspan(20);
    const auto bits = size32(data.size() * 8);
    const auto second = (bits >> 2) | 1;
    const auto leftover = data.size() % 64;
    Bytes padded = copy(data.first(data.size() - leftover));
    if (leftover >= 56) {
        append(padded, data.last(leftover));
        padded.push_back(0x80);
        padded.insert(padded.end(), 63 - leftover, 0);
        put(padded, bits);
        padded.insert(padded.end(), 56, 0);
        put(padded, second);
    } else {
        put(padded, bits);
        append(padded, data.last(leftover));
        padded.push_back(0x80);
        padded.insert(padded.end(), 55 - leftover, 0);
        put(padded, second);
    }
    std::array<std::uint32_t, 4> state{0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476};
    constexpr unsigned shifts[4][4]{{7, 12, 17, 22}, {5, 9, 14, 20}, {4, 11, 16, 23}, {6, 10, 15, 21}};
    for (std::size_t at = 0; at < padded.size(); at += 64) {
        auto [a, b, c, d] = state;
        for (unsigned i = 0; i < 64; ++i) {
            std::uint32_t f = 0, index = 0;
            if (i < 16) {
                f = (b & c) | (~b & d);
                index = i;
            } else if (i < 32) {
                f = (d & b) | (~d & c);
                index = (5 * i + 1) % 16;
            } else if (i < 48) {
                f = b ^ c ^ d;
                index = (3 * i + 5) % 16;
            } else {
                f = c ^ (b | ~d);
                index = (7 * i) % 16;
            }
            const auto constant = static_cast<std::uint32_t>(std::abs(std::sin(i + 1.0)) * 4294967296.0);
            const auto value = a + f + constant + word(padded, at + index * 4);
            a = d;
            d = c;
            c = b;
            b += std::rotl(value, static_cast<int>(shifts[i / 16][i % 4]));
        }
        state[0] += a;
        state[1] += b;
        state[2] += c;
        state[3] += d;
    }
    Bytes result;
    for (const auto value : state) {
        put(result, value);
    }
    std::array<std::uint8_t, 16> digest;
    std::copy(result.begin(), result.end(), digest.begin());
    return digest;
}

bool has_world_position(View binary) {
    const auto parts = chunks(binary);
    for (const auto& item : signature(find(parts, "ISGN").data)) {
        if (item.name == "TEXCOORD" && item.index == 3) {
            return true;
        }
    }
    return false;
}

Bytes sanitize_overlay(View native, std::uint32_t overlay_index, std::uint32_t buffer_index) {
    auto parts = chunks(native);
    const auto tag = code(parts).tag;
    const auto program = instructions(code(parts).data);
    const auto count = temps(program.ops);
    if (count > 4094) {
        throw std::runtime_error("vertex shader has no spare temporary registers");
    }
    Operations result;
    for (const auto& op : program.ops) {
        if (declaration(op) && opcode(op) != 104) {
            result.push_back(op);
        }
    }
    result.push_back({0x02000068, count + 2});
    const auto start = prefix(count, count + 1, buffer_index, overlay_index);
    result.insert(result.end(), start.begin(), start.end());
    for (const auto& op : program.ops) {
        if (!declaration(op)) {
            if (opcode(op) == 53) {
                throw std::runtime_error("custom-data instructions are unsupported");
            }
            result.push_back(remap(op, [&](auto& words, auto begin, auto kind, const auto& indices) {
                redirect_overlay(words, begin, kind, indices, buffer_index, overlay_index, count);
            }));
        }
    }
    for (auto& part : parts) {
        if (part.tag == tag) {
            part.data = encode(program.version, result);
        }
    }
    return container(parts);
}

Bytes append_effect(View native, View effect, std::uint32_t overlay_index) {
    const auto digest = checksum(native);
    if (!std::equal(digest.begin(), digest.end(), native.begin() + 4)) {
        throw std::runtime_error("input shader has an invalid checksum");
    }
    auto parts = chunks(native);
    const auto extra = chunks(effect);
    const auto inputs = signature(find(parts, "ISGN").data);
    const auto effect_inputs = signature(find(extra, "ISGN").data);
    const auto world = input(inputs, "TEXCOORD", 3), position = input(inputs, "SV_POSITION");
    const auto effect_world = input(effect_inputs, "TEXCOORD", 3);
    const auto effect_position = input(effect_inputs, "SV_POSITION"), effect_color = input(effect_inputs, "COLOR");
    const auto native_ops = instructions(code(parts).data).ops;
    const auto effect_ops = instructions(code(extra).data).ops;
    const auto original = temps(native_ops), overlay = original + 1, condition = original + 2, shift = original + 3;
    if (shift + temps(effect_ops) > 4096) {
        throw std::runtime_error("pixel shader has no spare temporary registers");
    }
    Operations body, result;
    for (const auto& op : effect_ops) {
        if (!declaration(op)) {
            body.push_back(remap(op, [&](auto& words, auto begin, auto kind, const auto& indices) {
                if (kind == 0) {
                    words.at(indices.at(0)) += shift;
                } else if (kind == 1) {
                    auto& reg = words.at(indices.at(0));
                    if (reg == effect_world) {
                        reg = world;
                    } else if (reg == effect_position) {
                        reg = position;
                    } else if (reg == effect_color) {
                        words.at(begin) &= ~(0xffU << 12);
                        reg = original;
                    } else {
                        throw std::runtime_error("unexpected effect input");
                    }
                }
            }));
        }
    }
    if (body.empty() || opcode(body.back()) != 62 || std::count_if(body.begin(), body.end(), [](const auto& op) {
                                                         return opcode(op) == 62;
                                                     }) != 1) {
        throw std::runtime_error("effect must have a single final return");
    }
    body.pop_back();
    for (const auto& op : native_ops) {
        if (declaration(op)) {
            result.push_back(op);
        }
    }
    unsigned buffers = 0;
    for (auto& op : result) {
        if (opcode(op) == 89 && op.at(2) == 1) {
            op.at(3) = std::max(op.at(3), overlay_index + 1);
            ++buffers;
        }
    }
    if (!buffers) {
        const auto binding = std::find_if(effect_ops.begin(), effect_ops.end(), [](const auto& op) {
            return opcode(op) == 89 && op.at(2) == 1;
        });
        if (binding == effect_ops.end()) {
            throw std::runtime_error("effect has no b1 constant buffer");
        }
        auto op = *binding;
        op.at(3) = overlay_index + 1;
        result.push_back(std::move(op));
        ++buffers;
    }
    if (buffers != 1) {
        throw std::runtime_error("expected one pixel constant buffer at b1");
    }
    std::set<std::uint32_t> declared;
    for (const auto& op : result) {
        if (opcode(op) >= 98 && opcode(op) <= 100) {
            declared.insert(op.at(2));
        }
    }
    for (const auto [reg, effect_reg] : {std::pair{world, effect_world}, std::pair{position, effect_position}}) {
        if (declared.contains(reg)) {
            continue;
        }
        const auto found = std::find_if(effect_ops.begin(), effect_ops.end(), [&](const auto& op) {
            return opcode(op) >= 98 && opcode(op) <= 100 && op.at(2) == effect_reg;
        });
        if (found == effect_ops.end()) {
            throw std::runtime_error("effect input declaration missing");
        }
        auto op = *found;
        op.at(2) = reg;
        result.push_back(std::move(op));
    }
    for (const auto& op : effect_ops) {
        if (opcode(op) == 101 && ((op.at(1) >> 12) & 0xff) == 12) {
            result.push_back(op);
        }
    }
    std::erase_if(result, [](const auto& op) {
        return opcode(op) == 104;
    });
    result.push_back({0x02000068, shift + temps(effect_ops)});
    const auto start = prefix(overlay, condition, 1, overlay_index);
    result.insert(result.end(), start.begin(), start.end());
    unsigned returns = 0;
    for (const auto& op : native_ops) {
        if (declaration(op)) {
            continue;
        }
        if (opcode(op) == 53) {
            throw std::runtime_error("custom-data instructions are unsupported");
        }
        if (opcode(op) == 62) {
            result.insert(result.end(), body.begin(), body.end());
            result.push_back(op);
            ++returns;
        } else {
            result.push_back(remap(op, [&](auto& words, auto begin, auto kind, const auto& indices) {
                if (kind == 2) {
                    if (indices.size() != 1 || words.at(indices[0]) != 0) {
                        throw std::runtime_error("multiple render targets are unsupported");
                    }
                    words.at(begin) &= ~(0xffU << 12);
                    words.at(indices[0]) = original;
                } else {
                    redirect_overlay(words, begin, kind, indices, 1, overlay_index, overlay);
                }
            }));
        }
    }
    if (!returns) {
        throw std::runtime_error("native shader has no return");
    }
    const auto shader = encode(0x50, result);
    for (auto& part : parts) {
        if (part.tag == "ISGN") {
            for (const auto& item : inputs) {
                if (item.reg == world) {
                    part.data.at(item.at + 21) |= 7;
                }
                if (item.reg == position) {
                    part.data.at(item.at + 21) |= 4;
                }
            }
        }
        if (part.tag == "OSGN") {
            part.data = find(extra, "OSGN").data;
        }
        if (part.tag == "SHDR" || part.tag == "SHEX") {
            part.tag = "SHEX";
            part.data = shader;
        }
    }
    return container(parts);
}

}
