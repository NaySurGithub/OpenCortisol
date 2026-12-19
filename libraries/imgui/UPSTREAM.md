# Dear ImGui upstream

Imported from `shyalice/ios_base` at commit
`da1ba36e5525d0371af2050d0eeb5becb2af78af`.

Only Dear ImGui's core sources and Metal renderer backend are retained. The
repository's tweak loader, overlay view, gesture code and private-framework
dependencies are intentionally excluded; Cortisol owns its jailed-iOS
lifecycle and input integration.

The Windows backends (`backends/imgui_impl_dx12.*`, `backends/imgui_impl_win32.*`)
come from `ocornut/imgui` tag `v1.92.7`. `v1.92.8` needs core
`ImGuiPlatformIO` members this core does not have yet.
