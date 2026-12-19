#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

// Windows 26.71 (1.26.71.1). See .dev/notes/versions/26.71/README.md for porting evidence.
namespace cortisol::layout {

    namespace Code {
        // bytes in a direct call (e8 rel32): a "...Call" site plus this is the instruction the callee returns to
        inline constexpr std::uintptr_t CallLength = 5;
        // 26.60: a 2-byte xor follows the renderLevel return and the next instruction is a jump target, so the
        // camera mid hook goes past the xor
        inline constexpr std::uintptr_t RenderLevelHookSkip = 2;
    } // namespace Code

    namespace Block {
        inline constexpr std::uintptr_t LocalPlayerClient = 0xDB0;
        inline constexpr std::uintptr_t Dimension = 0x0;
        inline constexpr std::uintptr_t DimensionRegionSlot = 0x0;
        inline constexpr std::uintptr_t MaxHeight = 0x38;
        inline constexpr std::uintptr_t MinHeight = 0x3A;
        inline constexpr std::uintptr_t LegacyBlock = 0x68;
        // BlockSource gained a slot before setBlock and getChunkAt(BlockPos const&).
        inline constexpr std::uintptr_t SetBlockSlot = 0x108;
        inline constexpr std::uintptr_t ChunkAtSlot = 0x148;
        inline constexpr std::uintptr_t LegacyName = 0x8;
        // ClientInstance::getRegion moved from slot 29 to slot 12 in 26.70.
        inline constexpr std::uintptr_t ClientRegionSlot = 0x60;
        inline constexpr std::uintptr_t DefaultState = 0x240;
        // BlockType vtable: const AABB& getVisualShape(const Block&, AABB& buffer); the base returns the type's own
        // shape (+0x1B8), carpets, slabs and the like fill the buffer (same slot on both targets)
        inline constexpr std::uintptr_t VisualShapeSlot = 0x50;
        // 26.60: reading blocks off the render thread goes around BlockSource's one-entry chunk cache (a weak_ptr at
        // +0xC0/+0xC8 the game thread also rewrites; racing it double-released a chunk). ChunkSource at +0x28 hands
        // out shared_ptr<LevelChunk> through vtable +0x18(out, const ChunkPos&); a chunk is ready at state byte +0xF0
        // >= 2 on client sources (BlockSource +0x1C == 1), >= 11 otherwise. subchunks: vector at +0x228, 104 bytes
        // each, block storage at +0x30, storage vtable +0x18(packed xzy) -> const Block*. 0 keeps the virtual path
        inline constexpr std::uintptr_t ChunkSource = 0x28;
        inline constexpr std::uintptr_t ChunkSourceGetSlot = 0x18;
        inline constexpr std::uintptr_t ChunkClientFlag = 0x1C;
        inline constexpr std::uintptr_t ChunkState = 0xF0;
        inline constexpr std::uintptr_t SubChunks = 0x228;
        inline constexpr std::size_t SubChunkStride = 104;
        inline constexpr std::uintptr_t SubChunkStorage = 0x30;
        inline constexpr std::uintptr_t StorageBlockSlot = 0x18;
    } // namespace Block

    namespace Control {
        inline constexpr std::uintptr_t Flags = 0x18;
        inline constexpr std::uint8_t Visible = 0x10;
        inline constexpr std::uintptr_t Name = 0x20;
        inline constexpr std::uintptr_t Children = 0x98;
        inline constexpr std::uintptr_t Components = 0xB8;
        inline constexpr std::uintptr_t LabelBinding = 0x148;
        inline constexpr std::uintptr_t LabelText = 0x1A0;
        // 26.60: the definition name moved and isn't verified, so skip that check like ios does; the root name is enough
        inline constexpr std::uintptr_t ViewDefinition = 0x0;
        inline constexpr std::uintptr_t DefinitionName = 0x228;
        inline constexpr std::uintptr_t ViewTree = 0x70;
        inline constexpr std::uintptr_t TreeHolder = 0x30;
        inline constexpr std::uintptr_t HolderRoot = 0x160;
    } // namespace Control

    namespace UIImage {
        // 26.70 native image renderer and its owning UI control.
        inline constexpr std::uintptr_t Control = 0x08;
        inline constexpr std::uintptr_t Position = 0x10;
        inline constexpr std::uintptr_t PositionFlags = 0x18;
        inline constexpr std::uint8_t PositionDirty = 0x01;
        inline constexpr std::uintptr_t Size = 0x48;
        inline constexpr std::uintptr_t Parent = 0x88;
    } // namespace UIImage

    namespace Effects {
        inline constexpr std::size_t MobEffectsSize = 24;
        // 26.70: the get-effect-by-id code (MobEffectsComponent, hash 0xE6A1B550) indexes id * 0xA8
        inline constexpr std::uintptr_t Stride = 0xA8;
        inline constexpr std::uintptr_t Id = 0x00;
        inline constexpr std::uintptr_t Duration = 0x04;
        inline constexpr std::uintptr_t Amplifier = 0x20;
    } // namespace Effects

    // 26.52: every Options getter (getGamma 0xFB7880 and its siblings) looks the option up through vtable slot 1
    // (this, Option** out, id), walks the override chain *(*(option + 8) + 0x238) and reads the float at +0x18
    namespace Options {
        inline constexpr std::uintptr_t LookupSlot = 1 * 8;
        inline constexpr bool LookupReturnsOption = false;
        inline constexpr std::uintptr_t OverrideOwner = 0x8;
        inline constexpr std::uintptr_t OverrideNext = 0x238;
        inline constexpr std::uintptr_t FloatValue = 0x18;
    } // namespace Options

    // 26.52, verified live: ClientInstance + 0x1A8 -> + 0x1440 holds the frame's view (rotation only, +0x388) and
    // projection (+0x408), both glm 4x4. ClientInstance + 0x1C0 -> + 0x468 holds the interpolated camera origin
    // (+0x660) and the live projection (+0xF58) whose x/y scale follows fov changes like sprinting
    // 26.52: what the game's own "vanilla.worldPlayersList" model reads for isLocalPlayerHosting / isInRealm
    // (windows writer 0x636CC61, ios 0x103A2154C). ClientInstance -> MinecraftGame -> Social::MultiplayerServiceManager
    namespace Session {
        inline constexpr std::uintptr_t Game = 0x1D0;
        inline constexpr std::uintptr_t Multiplayer = 0x1688;
        // byte, set while this game hosts the world it is in
        inline constexpr std::uintptr_t Hosting = 0x148;
        // object behind a mutex; its int below is non-zero while joined to a realm
        inline constexpr std::uintptr_t RealmSession = 0x58;
        inline constexpr std::uintptr_t RealmId = 0x58;
    } // namespace Session

    // 26.52 LevelChunk block actors (BlockSource::getBlockEntity, ios 0x10AED9020): unordered_map<ChunkBlockPos,
    // shared_ptr<BlockActor>>. msvc keeps its nodes on a circular list behind a head node, libc++ on a null-terminated
    // singly linked list; either way the BlockActor* sits at node + 0x18
    namespace BlockActors {
        inline constexpr std::uintptr_t ChunkActors = 0x14C8;
        inline constexpr bool CircularList = true;
        inline constexpr std::uintptr_t NodeActor = 0x18;
        // BlockActor::save writes x/y/z from +0x8/+0xC/+0x10, the BlockActorType byte is +0x14
        inline constexpr std::uintptr_t Position = 0x8;
        inline constexpr std::uintptr_t Type = 0x14;
        // Current lid animation value, followed by its previous value at +0x2F4.
        inline constexpr std::uintptr_t ChestOpenness = 0x2F0;
    } // namespace BlockActors

    namespace Fog {
        // LevelRendererCamera: camera-in-water byte, then the absolute fog start/end floats update_fog leaves behind
        inline constexpr std::uintptr_t InWater = 0x970;
        inline constexpr std::uintptr_t Start = 0x458;
        inline constexpr std::uintptr_t End = 0x45C;
    } // namespace Fog

    namespace Weather {
        // previous, current and target floats for rain, then the same three for lightning (26.52, both platforms)
        inline constexpr std::uintptr_t Levels = 0x34;
    } // namespace Weather

    namespace JumpDelay {
        // the jump cooldown patch at each JumpDelay site: the immediate byte of `mov dword [jump + 0x10], 10`
        inline constexpr std::uintptr_t PatchSize = 1;
        inline constexpr std::uint32_t Vanilla = 0x0A;
        inline constexpr std::uint32_t Cleared = 0x00;
    } // namespace JumpDelay

    namespace ContainerController {
        inline constexpr std::uintptr_t HoveredSlot = 0x1098;
        // SlotData {std::string collection; int slot @ +0x20} the screen treats as picked up, and the vtable offset of
        // the slot press that acts on it; 0 where not mapped
        inline constexpr std::uintptr_t SelectedSlot = 0x1048;
        inline constexpr std::uintptr_t PressSlot = 0x1B0;
    } // namespace ContainerController

    namespace UIRenderContext {
        // getLineLength(ctx, Font*, const std::string&, float font_size, bool show_color_symbols) -> float
        inline constexpr std::uintptr_t LineLengthSlot = 0x08;
    } // namespace UIRenderContext

    namespace AutoComplete {
        // ChatScreenController fields around its autocomplete component (windows from the tab handler 0x4E326D0)
        inline constexpr std::uintptr_t ControllerComponent = 0xDB8;
        inline constexpr std::uintptr_t ControllerText = 0xD60;
        inline constexpr std::uintptr_t OptionSize = 0x80;
    } // namespace AutoComplete

    namespace MoveActor {
        // server movement packets after their leading runtime id (+0x30): MovePlayer {x, y, z}, MoveActorAbsolute
        // {x, y, z}, and MoveActorDelta's u16 "which fields came" flags (1, 2, 4 = x, y, z) before its own
        // absolute {x, y, z} (same field order as ios, nothing string sized before the positions)
        inline constexpr std::uintptr_t MovePlayerPosition = 0x38;
        inline constexpr std::uintptr_t AbsolutePosition = 0x3C;
        inline constexpr std::uintptr_t DeltaFlags = 0x38;
        inline constexpr std::uintptr_t DeltaPosition = 0x3C;
    } // namespace MoveActor

    namespace AddPlayer {
        // The 26.70 AddPlayer dispatcher forwards to this client-handler slot.
        inline constexpr std::uintptr_t HandlerSlot = 0x780;
        inline constexpr std::uintptr_t Uuid = 0x30;
        inline constexpr std::uintptr_t Name = 0x40;
        inline constexpr std::uintptr_t RuntimeId = 0x60;
        inline constexpr std::uintptr_t Position = 0x88;
        inline constexpr std::uintptr_t Rotation = 0xA0;
        inline constexpr std::uintptr_t HeadYaw = 0xA8;
        inline constexpr std::uintptr_t GameType = 0x110;
        // the unique id inside the packet's abilities data, the one the handler adds the player under
        inline constexpr std::uintptr_t UniqueId = 0x160;
        // RemoveActorPacket: handler slot and its unique id field
        inline constexpr std::uintptr_t RemoveHandlerSlot = 0x720;
        inline constexpr std::uintptr_t RemoveUniqueId = 0x30;
    } // namespace AddPlayer

    namespace AttributeInstance {
        // respawning copies +0x78 into +0x7C, the current value; same on both builds
        inline constexpr std::uintptr_t Max = 0x78;
        inline constexpr std::uintptr_t Current = 0x7C;
    } // namespace AttributeInstance

    namespace LevelEvent {
        // LevelEventPacket on the captured client handler: event id, then position {x, y, z}; SimTimeScale (3007)
        // reads its scale from position x
        inline constexpr std::uintptr_t HandlerSlot = 0x6C8;
        inline constexpr std::uintptr_t EventId = 0x30;
        inline constexpr std::uintptr_t Position = 0x34;
    } // namespace LevelEvent

    namespace TextPacket {
        // createPacket(9) is already a raw message (body type 0, variant 0); only the text needs writing
        inline constexpr std::uintptr_t Message = 0xA8;
        // ClientNetworkHandler::handle(const NetworkIdentifier&, const TextPacket&) on the handler's vtable
        inline constexpr std::uintptr_t HandlerSlot = 0x760;
    } // namespace TextPacket

    namespace PlayerList {
        // Level vtable +0xA18 (0x117C560) hands out NonOwnerPointer<PlayerListManager> from Level + 0x4E0 (26.52 windows).
        // the manager starts with its unordered_map<mce::UUID, PlayerListEntry>; an entry is {ActorUniqueID, UUID,
        // name, xuid, platform id, ...}, laid out after the 16 byte key
        // 26.60: the map moved to +0x4E8 (probed live: 51 entries, names at the same entry offset)
        inline constexpr std::uintptr_t Manager = 0x4E0;
        inline constexpr std::uintptr_t EntryName = 0x10 + 0x18;
        // 26.52 PlayerListEntry stores SerializedSkinRef at value +0x80. The live SkinImage is at impl +0xA0;
        // its Windows byte storage pointer is +0x20 and the 64x64 RGBA byte count is +0x28.
        inline constexpr std::uintptr_t EntrySkin = 0x10 + 0x80;
        inline constexpr std::uintptr_t SkinImage = 0xA0;
        inline constexpr std::uintptr_t SkinImageWidth = 0x04;
        inline constexpr std::uintptr_t SkinImageHeight = 0x08;
        inline constexpr std::uintptr_t SkinImageBytes = 0x20;
        inline constexpr std::uintptr_t SkinImageBytesSize = 0x28;
    } // namespace PlayerList

    namespace ScreenModel {
        // ClientInstanceScreenModel: the NonOwnerPointer<IClientInstance> sendChatMessage checks, its control block at
        // ClientControl and the instance at Client (26.52 windows, read from sendChatMessage 0x18858C0)
        inline constexpr std::uintptr_t ClientControl = 0x48;
        inline constexpr std::uintptr_t Client = 0x58;
    } // namespace ScreenModel

    namespace DebugCamera {
        // DebugCameraSystem's tick argument holds the client EntityRegistry here. the camera the frame renders is the
        // newest entity with a MinecraftCamera::RenderCameraComponent; its MinecraftCamera::CameraComponent
        // (TransformSize bytes) keeps the view rotation as a glm quaternion {x, y, z, w} at Rotation and the eye
        // position at Position. 26.70 moved both by 8 bytes and grew the component.
        inline constexpr std::uintptr_t SystemRegistry = 0x10;
        inline constexpr std::size_t TransformSize = 296;
        inline constexpr std::uintptr_t Rotation = 0x38;
        inline constexpr std::uintptr_t Position = 0x48;
    } // namespace DebugCamera

    namespace Camera {
        inline constexpr std::uintptr_t ClientMatrices = 0x1D0;
        inline constexpr std::uintptr_t Matrices = 0x1680;
        inline constexpr std::uintptr_t View = 0x3C0;
        inline constexpr std::uintptr_t Projection = 0x440;
        inline constexpr std::uintptr_t ClientCamera = 0x1F0;
        inline constexpr std::uintptr_t Camera = 0x488;
        inline constexpr std::uintptr_t Origin = 0x660;
        inline constexpr std::uintptr_t LiveProjection = 0xF58;
    } // namespace Camera

    // 26.52: the server accepts the client position outright when the squared distance to its own is <= this float
    namespace ServerChecks {
        inline constexpr std::uintptr_t AcceptThreshold = 0x8;
        // byte gating that accept; it stays 0 in a plain singleplayer world
        inline constexpr std::uintptr_t AcceptEnabled = 0xC;
    } // namespace ServerChecks

    namespace GameMode {
        inline constexpr std::uintptr_t PlayerGameMode = 0xAE0;
        inline constexpr std::uintptr_t BuildBlockSlot = 6 * 8;
        // what a real left click on an entity calls (probed live on 26.52): 0x25A0570 -> 0x2599CB0(actor, true, hit point).
        // slot 14 (0x2598F80, attack with a mode int) goes out as a packet but the server never applies it
        inline constexpr std::uintptr_t AttackSlot = 15 * 8;
        // LocalPlayer::swing 0x47638C0, the only other AnimatePacket builder sitting in a player vtable
        inline constexpr std::uintptr_t PlayerSwingSlot = 109 * 8;
        // how far the current block is broken, 0..1 (26.52 windows: GameMode::stopDestroyBlock 0x259BBF0 zeroes it)
        inline constexpr std::uintptr_t DestroyProgress = 0x24;
    } // namespace GameMode

    namespace UIRenderContext {
        // the vtable slots that draw (everything else measures, flushes or clips); the ios order one lower, msvc keeps a single destructor
        // 26.60 inserted a slot at 4 (a second drawText that also returns its out argument, left alone since a muted
        // stub can't return it); everything after moved +1 (drawText 5 -> 6, vtable 0xF2D18C0 vs 26.52 0xE9958B0)
        inline constexpr int DrawSlots[] {5, 6, 8, 9, 15, 16, 20, 29};
        // 41 slots on 26.60 (setupAndRender calls slot 40, past the 26.52 table)
        inline constexpr std::size_t VtableSize = 41;
    } // namespace UIRenderContext

    namespace Xray {
        inline constexpr std::uintptr_t BlockCache = 0x6B0;
        inline constexpr std::uintptr_t TessellatorColor = 0x1B0;
        inline constexpr std::uintptr_t TessellatorHasColor = 0x1B4;
        // arm64 tessellator: a colour also marks this "colour attribute present" byte unless byte +0 locks the
        // vertex format (every colour write in the 26.52 face code does it); 0 where the color call handles it
        inline constexpr std::uintptr_t TessellatorColorFormat = 0x0;
        // byte the inlined Block::getRenderLayer reads from the BlockType; 0 where a hook replaces it
        inline constexpr std::uintptr_t LegacyRenderLayer = 0x0;
    } // namespace Xray

    namespace LevelChunk {
        // ChunkPos {int x, z}; 26.70 generators hand &chunk+0x78 to WorldGenerator::_createStructuresForChunk
        inline constexpr std::uintptr_t Position = 0x78;
    } // namespace LevelChunk

    namespace Hit {
        inline constexpr std::uintptr_t PlayerLevel = 0x200;
        inline constexpr std::uintptr_t GetHitResult = 0xA78;
        inline constexpr std::uintptr_t HitType = 0x18;
        inline constexpr std::uintptr_t HitFace = 0x1C;
        inline constexpr std::uintptr_t HitBlock = 0x20;
        inline constexpr std::uintptr_t HitPoint = 0x2C;
        // enough of a HitResult to copy it whole; the handlers read nothing past +0x88
        inline constexpr std::size_t HitResultSize = 0x90;
    } // namespace Hit

    namespace Inventory {
        inline constexpr std::uintptr_t PlayerInventory = 0x5F8;
        inline constexpr std::uintptr_t SelectedSlot = 0x10;
        inline constexpr std::uintptr_t InventoryContainer = 0xB8;
        inline constexpr std::uintptr_t StackItem = 0x8;
        inline constexpr std::uintptr_t StackBlock = 0x18;
        inline constexpr std::uintptr_t StackAux = 0x20;
        inline constexpr std::uintptr_t StackCount = 0x22;
        // The serialized item name uses an owned string or a string view in 26.70.
#define CORTISOL_ITEM_NAME_HAS_VIEW 1
        inline constexpr std::uintptr_t ItemName = 0xD8;
        inline constexpr std::uintptr_t ItemNameKind = 0xF8;
        inline constexpr std::uintptr_t ItemIconAtlas = 0x10;
        inline constexpr std::uintptr_t ItemIconFrame = 0x58;
        inline constexpr std::uintptr_t ItemIconKey = 0x68;
        inline constexpr std::uintptr_t ItemIconKeyOverride = 0x0;
        inline constexpr std::uintptr_t ItemMaxDamage = 0x150;
        inline constexpr std::uintptr_t StackUserData = 0x10;
        inline constexpr std::uintptr_t TagMap = 0x8;
        inline constexpr std::uintptr_t IntTagValue = 0x8;
        inline constexpr std::uintptr_t StringTagValue = 0x8;
        // ListTag: std::vector<std::unique_ptr<Tag>> right after the vtable, same order in msvc and libc++
        inline constexpr std::uintptr_t ListTagItems = 0x8;
        inline constexpr std::size_t EquipmentSize = 16;
        inline constexpr std::uintptr_t EquipmentArmor = 0x8;
        inline constexpr std::uintptr_t SyncSelectedSlot = 0x8E0;
        inline constexpr std::uintptr_t GetItemSlot = 7 * 8;
    } // namespace Inventory

    // packet vtable getId slot, handler pointer, dispatcher handle slot (itanium has two destructors first)
    namespace Packet {
        inline constexpr std::uintptr_t IdSlot = 8;
        inline constexpr std::uintptr_t Handler = 0x20;
        inline constexpr std::uintptr_t HandleSlot = 8;
    }

    namespace Lookup {
        inline constexpr std::uintptr_t ContextRegistry = 0x10;
        inline constexpr std::uintptr_t ContextIdentifier = 0x18;
        inline constexpr std::uintptr_t BucketsBegin = 0x48;
        inline constexpr std::uintptr_t BucketsEnd = 0x50;
        inline constexpr std::uintptr_t NodesBegin = 0x68;
        inline constexpr std::uintptr_t NodesEnd = 0x70;
        inline constexpr std::uintptr_t NodeSize = 0x20;
        inline constexpr std::uintptr_t NodeKey = 0x08;
        inline constexpr std::uintptr_t NodeStorage = 0x10;
        inline constexpr std::uintptr_t SparseBegin = 0x08;
        inline constexpr std::uintptr_t SparseEnd = 0x10;
        inline constexpr std::uintptr_t PackedPages = 0x50;
        inline constexpr std::uint32_t EntityMask = 0x3FFFF;
        inline constexpr std::uint32_t VersionMask = 0xFFFC0000;
    } // namespace Lookup

    namespace ItemActor {
        // the dropped item's ItemStack, inline in the actor (26.52 windows: ItemActor::readAdditionalSaveData loads "Item" into this)
        inline constexpr std::uintptr_t Stack = 0x3E8;
    } // namespace ItemActor

    namespace ItemActorRenderer {
        // 26.70 at Animate: RBX is the actor, R15 the top world matrix, XMM6 the partial tick.
        inline constexpr std::uintptr_t Age = 0x480;
        // The native renderer uses these locals to choose the extra lift for a block model.
        inline constexpr std::uintptr_t Block = 0xF8;
        inline constexpr std::uintptr_t NoBlock = 0x100;
        inline constexpr std::uintptr_t BlockRenderFlags = 0x141;
    } // namespace ItemActorRenderer

    namespace MoveInput {
        inline constexpr std::size_t MoveInputSize = 100;
        inline constexpr std::uintptr_t RawState = 0x10;
        // normalized {left, forward} move direction; the touch joystick only writes this, no bits (26.52 windows: same struct as ios, 100 bytes with the bits at 0x10)
        inline constexpr std::uintptr_t MoveVector = 0x24;
    } // namespace MoveInput

    namespace NameTag {
        // the actor's type identifier std::string ("minecraft:fireball"), read by name tags, anti fireball and targeting
        inline constexpr std::uintptr_t ActorIdentifier = 0x210;
        inline constexpr std::size_t ActorOwnerSize = 8;
        inline constexpr std::uintptr_t ContextRegistry = 0x10;
        inline constexpr std::uintptr_t ContextIdentifier = 0x18;
        inline constexpr std::uintptr_t SynchedData = 0x150;
        inline constexpr std::uintptr_t ItemString = 0x10;
        // the frame's name tag entry handed to the text draw: its world position {x, y, z} (26.52 windows, tags 0x90 apart)
        inline constexpr std::uintptr_t TagPosition = 0x50;
    } // namespace NameTag

    // actor extraction sites the chams hooks patch (ActorRender::Overlay*, SetupActorShaderCall), checked before hooking
    namespace Chams {
        inline constexpr std::uintptr_t OverlayOnStack = 0x2C0;
        inline constexpr std::array<std::uint8_t, 12> ActorBytes {0x4C, 0x8B, 0x46, 0x10, 0x8B, 0x56, 0x18, 0x45, 0x8B, 0x48, 0x50, 0x4D};
        inline constexpr std::array<std::uint8_t, 12> ColorBytes {0x49, 0x8B, 0x94, 0x24, 0xB0, 0x02, 0x00, 0x00, 0x49, 0x3B, 0x94, 0x24};
        inline constexpr std::array<std::uint8_t, 12> SetupBytes {0xE8, 0xEC, 0x01, 0x00, 0x00, 0x48, 0x8B, 0x84, 0x24, 0xA8, 0x00, 0x00};
        inline constexpr std::array<std::uint8_t, 12> StoreBytes {0x49, 0x83, 0x84, 0x24, 0xB0, 0x02, 0x00, 0x00, 0x10, 0xEB, 0x14, 0x48};
        // at OverlayActor: actor in RSI since 26.70 (RDI before), AL = hurt override, R13B = explicit colour stream and
        // R12B the "any overlay" gate, same flags as the RDI builds
        inline constexpr bool ActorInRdi = false;
        inline constexpr bool ActorInRsi = true;
    } // namespace Chams

    // entity mask: cached PSO bind (RDX = PSO, RBX = submit frame) and the frame/renderer fields it reads
    namespace EntityMask {
        inline constexpr std::uintptr_t PipelineBind = 0xCBA1680;
        inline constexpr std::array<std::uint8_t, 12> PipelineBytes {0xFF, 0x15, 0xBA, 0xE6, 0x14, 0x04, 0x90, 0x48, 0x89, 0xB3, 0xC8, 0x01};
        inline constexpr std::uintptr_t FrameContext = 0xC0;
        // qword handle now, the low 11 bits index the program table
        inline constexpr std::uintptr_t FrameProgram = 0x180;
        inline constexpr std::uintptr_t Programs = 0xB62178;
        inline constexpr std::uintptr_t ProgramStride = 0xF8;
    } // namespace EntityMask

    // misplace: RenderPosition::Set return inside ActorRender::Extract and the caller frame's viewer slot
    namespace Misplace {
        inline constexpr std::uintptr_t ReturnAfterCall = 0xF;
        inline constexpr std::ptrdiff_t CallerViewer = 0x98;
    } // namespace Misplace

    // incoming: receive loop frame at the dispatch check
    namespace Incoming {
        inline constexpr std::uintptr_t Callback = 0x478;
        inline constexpr std::uintptr_t Packet = 0x410;
        inline constexpr std::uintptr_t Control = 0x418;
        // NetworkIdentifier* spilled to [rbp+0x4A0], rdi holds something else now
        inline constexpr std::uintptr_t IdentifierSlot = 0x4A0;
    } // namespace Incoming

    // chams live reload: material cache lookup entries (prologue fingerprints) and the backend defines map (copied in at 0xBCD0FE0, unchanged)
    namespace ChamsReload {
        inline constexpr std::size_t BackendDefines = 0x2A8;
        // resource block -> native payload pointer // 48-byte block now, payload written at +40 by QueueMaterial
        // QueueMaterial output: index of the returned shared_ptr's object word (26.60 writes {object, control} at out+0)
        inline constexpr std::size_t QueueResult = 0;
        // cached client -> resource block object (no vtable: {resource object, control}); payload stays at block + 24
        inline constexpr std::size_t ClientBlock = 0;
        inline constexpr std::array<std::uint8_t, 16> LookupBytes {0x55, 0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56, 0x57, 0x53, 0x48, 0x81, 0xEC, 0x20, 0x02, 0x00};
        inline constexpr std::array<std::uint8_t, 16> OverridesBytes {0x55, 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x53, 0x48, 0x81, 0xEC, 0xB8};
        inline constexpr std::array<std::uint8_t, 16> QueueBytes {0x55, 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x53, 0x48, 0x81, 0xEC, 0x28};
    } // namespace ChamsReload

    // MinecraftGame's resource pack listener base sits this far into it: its notify passes this - n to the reload
    namespace PackSwitcher {
        inline constexpr std::uintptr_t GameFromListener = 0xC0;
    } // namespace PackSwitcher

} // namespace cortisol::layout
