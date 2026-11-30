# Host preview recipe

`passport-os-devtools` opens this checkout and includes `passport_host_preview.cmake`.

| 位置 | 职责 |
|------|------|
| DevTools | PC 窗口、按键桥、ESP/硬件桩、`esp_http_server` 宿主机监听、通用 Wi-Fi seed/connect 钩子 |
| 本目录配方 | 决定预览编进哪些本仓库 UI 源码（含真实 `home_upload.cc`） |
| `shims/` | 本仓库的 host 占位（资源路径、音频、天气、尚未编入的应用）；`host_preview_setup.cc` 在启动时 seed 模拟 AP |

## Phone setup on host

1. Pull a DevTools build that includes the host `esp_http_server` stub and `WifiManager::HostSeedScanResult` / `GetApWebUrl()` loopback URL.
2. Open this project in DevTools; enter **手机设置**.
3. The screen shows `127.0.0.1:<port>` (not `192.168.4.1`). Open that URL in a computer browser.
4. Connect to the seeded **Preview-WiFi** (any password ≥ 8 chars, or empty if you seed an open AP), save name/city, finish — preview returns to the illustrated home with the Q character when the name is non-empty.

Device hotspot behavior at `192.168.4.1` is unchanged.

扩展真预览：把应用源码加进 `passport_host_preview.cmake`，并删掉 `shims/registry_placeholders.cc` 里对应项。
