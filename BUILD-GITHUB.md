# 用 GitHub Actions 编译 IPA

本地没有 macOS/Xcode，所以编译放到 GitHub 的 macOS 虚拟机上跑。仓库里已经准备好：

- `.github/workflows/build-ipa.yml` —— 云端归档 + 打包 + 上传/发布
- `ci/make-ipa.sh` —— 把 `xcarchive` 打成可侧载的 `LiveContainer.ipa`（ad-hoc 签名 + 内置 entitlements）
- `Scripts/fetch-bundled-dependencies.py` —— 构建时拉取 `libidevice_ffi.a`、`LiveExec32.ipa`（两个二进制不进仓库）

## 为什么还需要你点两下

当前对话里的 GitHub 集成只有读权限，`POST /user/repos`、`git/refs`、`fork` 全部返回
`403 Resource not accessible by integration`，所以没法替你建仓库、也没法替你 push。
本地这个提交已经做好了（`git log` 可见），你只需要把它推上去。

## 三步搞定

### 1. 建一个空仓库

打开 https://github.com/new

- Repository name：`lc-strata-jit`（随便取）
- 选 **Public**（公开仓库的 Actions 免费且不限时长；私有仓库 macOS 机时按 10 倍扣）
- **不要**勾 Add a README / .gitignore / license，保持空仓库

### 2. 推送本地这个提交

在 `E:\wejian\桌面\容器\LiveContainer-JIT` 目录里执行（把 `<你的用户名>` 换成实际账号）：

```bash
git remote add origin https://github.com/<你的用户名>/lc-strata-jit.git
git push -u origin main
```

推送时 Windows 的 Git 凭据管理器会弹一次浏览器登录，登录完就过了。
仓库只有 1.7 MB（两个大二进制已忽略，交给 CI 下载）。

### 3. 等 Actions 跑完

推送成功后自动触发 `构建 LiveContainer IPA`：

- 构建页：`https://github.com/<你的用户名>/lc-strata-jit/actions`
- 产物 1：Artifacts → `LiveContainer-ipa`（登录后可下载，保留 90 天）
- 产物 2：Release → tag `jit-build` → `LiveContainer.ipa`（**免登录直接下载**，推荐用这个）

下载后丢给 SideStore / AltStore 安装即可（会被重新签名，App ID 用你自己的）。
注：`JITHelper` 需要 profile 覆盖到 `$(BUNDLE_ID).JITHelper` 这个 App ID，否则内置 JIT 起不来。

## 构建过程做了什么

1. `setup-xcode` 选 Xcode 26.2
2. 补 `litehook` / `fishhook` 子模块源码（zip 下载的源码不带子模块）
3. `fetch-bundled-dependencies.py` 从 Strata `v3.8.11-r11` release 拉两个二进制并校验 SHA-256
4. `xcodebuild archive`，`CODE_SIGNING_ALLOWED=NO`（模拟器式免签归档）
   - 期间跑 `Scripts/embed-jit-helper.py`：复制 ShareExtension 生成 `JITHelper.appex`，写入 `zh-Hans` 的 `InfoPlist.strings`，并把 `LiveExec32.ipa` 放进 `BundledRuntime`
5. `ci/make-ipa.sh` 组装 `Payload/`，替换 entitlements 里的 `$(...)` 变量，由内到外 ad-hoc 签名，压缩成 IPA
6. 上传 artifact，并发布到 `jit-build` release

## 可能要等 / 可能要改

- **首次 20~40 分钟**：`StosSign` 依赖的 OpenSSL / swift-crypto 要现场解析并编译，第一次最慢。
- **失败先看日志**：workflow 在失败时会自动 `grep "error:"`，日志也上传成 `xcodebuild-log` artifact。
- **Xcode 版本**：写死 `26.2`（与你现在能跑通的构建一致）。如果 GitHub 上该版本已下架，
  把 `xcode-version: '26.2'` 改成 `'latest-stable'`。
- **只想重新构建不推送**：Actions 页面上选 `构建 LiveContainer IPA` → Run workflow。

## 如果希望全自动

给当前 GitHub 集成加上仓库的 `Contents: write` + `Administration: write`（安装设置里改权限），
或者提供一个 Personal Access Token，我就能直接建仓库、推送、甚至轮询构建结果。
