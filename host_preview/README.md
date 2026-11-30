# Host preview recipe

`passport-os-devtools` opens this checkout and includes `passport_host_preview.cmake`.

| 位置 | 职责 |
|------|------|
| DevTools | PC 窗口、按键桥、ESP/硬件桩 |
| 本目录配方 | 决定预览编进哪些本仓库 UI 源码 |
| `shims/` | 本仓库的 host 占位（资源路径、音频、尚未编入的应用） |

扩展真预览：把应用源码加进 `passport_host_preview.cmake`，并删掉 `shims/registry_placeholders.cc` 里对应项。
