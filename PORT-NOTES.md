# LiveContainer + Strata 2.0 内存扩展 JIT（移植版）

本项目以 **上游 LiveContainer（main）为主/base**，把 Strata `v2.0.0` tag 的两组能力移植进来：

1. **内置 JIT**（Built-in JIT）：设备配对文件 + LocalDevVPN + StikJIT helper，无需外部 JIT App。
2. **内存扩展**（Increased Memory）：登录 Apple 账号请求 `INCREASED_MEMORY_LIMIT`（可选 RAM bypass），并对 host/guest 进程做真实内存上报。

原有的 LiveContainer 架构（ZSign 之外的签名实现、LivePlugInSupport、多任务结构、本地化、SideStore 等）保持不变。

---

## 移植了什么

### 新增文件（自包含）
- `LiveContainer/StrataProcessMemory.{h,m}` — 进程内存采样（`os_proc_available_memory` + `task_info`），写入共享容器 `Library/StrataDiagnostics/`。
- `LiveProcess/StrataGuestMemory.{h,m}`、`StrataJITGuestGate.{h,m}` — guest 侧：等待调试器附加后才进入 runtime。
- `LiveContainerSwiftUI/MultitaskSupport/StrataGuestAcknowledgement.h` — guest 启动 token 校验。
- `LiveContainerSwiftUI/Views/`：
  - `LiveBoardBuiltInJIT.swift` — 内置 JIT 引擎（配对文件校验、helper 启动、进度/握手）。
  - `LiveBoardJITSetup.swift` — JIT 设置界面（导入配对文件、设备地址、准备设备）。
  - `StrataMemoryCapabilities.swift` / `StrataMemoryRequestPolicy.swift` — Apple 账号登录与 capability 请求界面。
  - `StrataPairingRecord.swift`、`StrataJITHandoff.swift`、`StrataJITScriptPolicy.swift`、`StrataJITScriptSelection.swift`。
- `ShareExtension/StikJIT/*.swift`（11 个文件）— StikJIT 引擎。
- `ShareExtension/StrataJITWorker.swift`、`StrataJITScriptSafety.swift` — headless JIT helper 逻辑。
- `Vendor/StikJIT/`（idevice/iokit modulemap + 头文件 + 静态库）、`Vendor/StosSign/`（本地 Swift Package）。
- `Scripts/embed-jit-helper.py`、`fetch-bundled-dependencies.py`、`bundled-dependencies.json`。
- `Resources/BundledRuntime/`（`LiveExec32.ipa`、`universal.js`、`legacy.js`、许可证）。
- 二进制依赖 `libidevice_ffi.a` 与 `LiveExec32.ipa` 已从 Strata R11 release 取回，SHA-256 与 `Scripts/bundled-dependencies.json` 中的固定值一致。

### 修改的共享文件
- `LiveContainerSwiftUI/Utilities/LCUtils.{h,m}` — 新增 `strataCanDebug` / `strataMemoryStatus` / `strataStartJITHelper` / `strataStopJITHelper` / `strataShowJITFailure` / `strataPresentFullscreenGuestWithPID`；`launchMultitaskGuestApp` 增加 `waitForJIT:` 变体用于生成启动 token。**保留上游签名实现**（未引入 Strata 的 ZSign 改动）。
- `LiveContainerSwiftUI/Models/LCAppModel.swift` — 内置 JIT 走独立 guest 进程；脚本选择用 `resolvedJITScript`。
- `LiveContainerSwiftUI/Views/AppList/LCAppListView.swift` — `jitLaunch(withPID:)` 增加内置 JIT 分支。
- `LiveContainerSwiftUI/Utilities/LCUtilsExtensions.swift` — `askForJIT` 对内置 JIT 短路。
- `LiveContainerSwiftUI/Views/Settings/LCSettingsView.swift` — `JITEnablerType.BuiltIn` + 设置入口。
- `LiveContainerSwiftUI/MultitaskSupport/AppSceneViewController.{h,m}`、`DecoratedAppSceneViewController.{h,m}` — guest 启动 token 注入与握手。
- `LiveContainer/LCBootstrap.m` — 进程内存采样入口。
- `LiveProcess/main.m` — guest JIT 门闩 + 内存诊断入口（保留上游 LivePlugIn 逻辑）。
- `ShareExtension/ShareExtensionHandler.swift` — JIT helper 请求路由。
- `xcconfigs/ShareExtension.xcconfig` — StikJIT vendor module include path + `libidevice_ffi` 链接。
- `LiveContainer.xcodeproj/project.pbxproj` — 注册 `StrataProcessMemory.m`、StosSign 本地 Swift Package 及其产品依赖、JIT helper 组装脚本。**未修改** Xcode scheme/target 名称（仍为 LiveContainer）。

Entitlements：上游 `entitlements.xml` 与 `LiveProcess.entitlements` 已含 `com.apple.developer.kernel.increased-memory-limit` 与 `get-task-allow`，无需额外变更。

---

## 如何构建

需要 Xcode 26+、iPhoneOS SDK、可用的 Apple 签名账号。

```bash
cd LiveContainer-JIT
python3 Scripts/fetch-bundled-dependencies.py   # 校验/补齐固定二进制依赖
xcodebuild -project LiveContainer.xcodeproj -scheme LiveContainer \
  -configuration Release -sdk iphoneos -destination 'generic/platform=iOS' \
  CODE_SIGNING_ALLOWED=NO build
```

postbuild 脚本会在真机构建时把 `ShareExtension.appex` 复制为 `JITHelper.appex` 并嵌入 `BundledRuntime`。签名安装后需确保 `$(BUNDLE_ID).JITHelper` 这个 App ID 在签名 profile 中被覆盖（“Keep App Extensions”）。

---

## 运行时使用

1. **JIT 准备**：设置 → Built-in JIT setup → 导入**远程配对文件**（不是 USB 配对文件）→ 保持 LocalDevVPN 已连接、打开开发者模式 → 填 SideStore 的设备 IP / RemotePair port → “Prepare device”。
2. **带 JIT 启动**：应用详情页开启 JIT 脚本（如需要），从 App Library 长按 → Launch with JIT。Guest 会在调试器附加后才进入 runtime。
3. **内存扩展**：设置 → Memory and signing permissions → 用 SideStore 相同的 Apple ID / anisette 服务登录 → 选择 host 与 guest App ID → Apply extra memory。之后**重新通过 SideStore 安装**并保持所有 extensions，刷新不一定保留 entitlement。RAM bypass（`INCREASED_MEMORY_LIMIT_DEBUGGING`）仅付费开发者账号可用，且只在附加调试器（JIT 启动）时提高上限。
4. **查看内存**：在同一页面刷新状态；真实 guest 采样每 5 秒更新一次，区分“已请求到的 entitlement”和“iOS 实际报告的可用内存”。

---

## 已知限制（与 Strata 2.0 相同）
- LiveExec32 仍需要 JIT；本移植没有引入无 JIT 的 ARMv7 解释器/AOT。
- entitlement 是否生效、具体内存上限由 Apple 签名 profile 与 iOS 决定；请求不等于保证。
- 普通 in-process guest 无法在另一个主进程 guest 运行时独立挂起；内置 JIT 使用独立 LiveProcess guest，具备独立生命周期。
- Metal HUD / Game Mode 属于 Strata launcher 的 UI 功能，未在本次“内存扩展 JIT”移植范围内。
- 三栏启动器、壁纸、图标自定义、Folder、App Switcher 等 Strata UI 未移植；本项目仍是原生 LiveContainer UI。

> 本移植只移植 JIT/内存相关能力，不依赖 Apple、Sony、Valve；凭据仅在内存中用于当次会话。
