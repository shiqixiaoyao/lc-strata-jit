# 用 GitHub Actions 编译 IPA

**结果：已构建成功。** 这是一份 LiveContainer（上游 main `5e25b29`）+ Strata 2.0 内存扩展 JIT 的
简体中文移植版，云端 macOS 虚拟机编译，ad-hoc 签名。

| | |
|---|---|
| 仓库 | https://github.com/shiqixiaoyao/lc-strata-jit |
| 下载（免登录） | https://github.com/shiqixiaoyao/lc-strata-jit/releases/download/jit-build/LiveContainer.ipa |
| 构建记录 | https://github.com/shiqixiaoyao/lc-strata-jit/actions/runs/47824583539 |
| 本地副本 | `E:\wejian\桌面\容器\deliverables\LiveContainer.ipa`（26.6 MB，解压 46.8 MB） |

## 产物里有什么

- `Payload/LiveContainer.app/LiveContainer` + `Frameworks/`：`LiveContainerShared`、`LiveContainerSwiftUI`、
  `SideStoreSupport`、`TweakLoader.dylib`、`CydiaSubstrate`
- `PlugIns/`：`ShareExtension.appex`、`LaunchAppExtension.appex`、`LiveProcess.appex`、
  **`JITHelper.appex`**（构建时由 `Scripts/embed-jit-helper.py` 从 ShareExtension 复制生成，中文名
  「Strata JIT 辅助组件」）
- `BundledRuntime/LiveExec32.ipa`（32 位运行时）+ `legacy.js` / `universal.js`（JIT 脚本）
- `zh-Hans.lproj/Localizable.strings`：143 条界面汉化；`JITHelper.appex/zh-Hans.lproj/InfoPlist.strings`
- 18 个 `_CodeSignature`：主程序和 4 个扩展都已 ad-hoc 签名，`entitlements.xml` 已嵌入
  （`increased-memory-limit`、`get-task-allow`、健康、App Group 等键）

## 安装

1. 下载 IPA，用 SideStore / AltStore 侧载（会被重新签名，App ID 用你自己的）。
2. profile 需要覆盖 `$(BUNDLE_ID).JITHelper` 这个 App ID，否则内置 JIT 起不来。
3. 内置 JIT 还需要：Developer Mode 开、LocalDevVPN 连、配对文件已导入。

## 构建流水线

`.github/workflows/build-ipa.yml`（`macos-latest` + Xcode 26.2）：

1. checkout 拉源码 → 补 `litehook` / `fishhook` 子模块源码
2. `Scripts/fetch-bundled-dependencies.py` 从 Strata `v3.8.11-r11` release 拉
   `libidevice_ffi.a`、`LiveExec32.ipa` 并校验 SHA-256（二进制不入仓库）
3. `xcodebuild archive ... CODE_SIGNING_ALLOWED=NO`，期间跑 `embed-jit-helper.py`
4. `ci/make-ipa.sh`：组装 `Payload/`，替换 entitlements 里的 `$(...)` 变量，由内到外 ad-hoc 签名、压缩
5. 上传 `LiveContainer-ipa` artifact + 发布到 `jit-build` 预发布 release

想重新构建：Actions 页面 → `构建 LiveContainer IPA` → Run workflow。

## 三次踩坑（都已修，留存备查）

| 现象 | 原因 | 修法 |
|---|---|---|
| `Undefined symbol _StrataStartProcessMemoryDiagnostics` | `StrataProcessMemory.m` 只挂到了只含 `main.c` 的瘦主程序 target，调用方却在 `LiveContainerShared` | 改挂到 `LiveContainerShared` 的 Sources 阶段（`E1292BD2…`） |
| 同上，改完仍报 | `PBXFileReference` 对象根本没写进 `project.pbxproj`，Xcode 把这条 build file 当悬空引用丢掉，从未编译 | 补 `A2000…02/03` 两个 `PBXFileReference` |
| ShareExtension 链接缺 `_rp_pairing_file_read`、`_tunnel_create_rppairing` 等 | target 级 `OTHER_LDFLAGS = ""` 覆盖了 xcconfig，`-lidevice_ffi` 没进链接命令行 | 改成 `OTHER_LDFLAGS = "$(inherited)"`，并把 `-Wl,-hidden-lidevice_ffi` 换成 `-Wl,-lidevice_ffi` |
