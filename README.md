# BDAuxiliary

[![License: GPL v2](https://img.shields.io/badge/License-GPL_v2-blue.svg)](LICENSE)

> **这是一个 wish coding 项目**：需求用自然语言描述，代码由 AI 辅助生成，再在真机上验证。

棕色尘埃2（BrownDust II）安卓端内容版本调整模块，功能灵感来自 PC 端 **BrowndustX**。

已在 **LSPosed** 和 **NPatch** 下测试通过。

- 游戏版本：2.40.15
- 架构：arm64-v8a
- 系统：Android 8+

## 功能

- **美术版本**：Play Store / ONEstore / R18
- **语音版本**：Play Store / R18
- **语音回退**：选择版本缺失时自动配对另一套语音资源
- **Spine 动画回退**：`_v2` / `_v3` 动画缺失时自动退回基础动画（始终开启）
- **运行状态**：设置页显示游戏版本、适配状态和 13 项 Hook / 偏移报告
- **授权卡片**：显示当前使用的 Shizuku / SUI / root 及 uid
- **桌面图标可隐藏**：之后可从 LSPosed / NPatch 模块入口或快捷设置磁贴打开

## 安装

1. 安装 `BDAuxiliary.apk`。
2. 启用模块：
   - **LSPosed**：模块 → BDAuxiliary → 启用，作用域勾选 `com.neowizgames.game.browndust2`
   - **NPatch**：按 NPatch 的模块流程导入并启用
3. 打开 BDAuxiliary，点击顶部授权卡片完成授权（Shizuku、SUI 或 root 任一即可）。
4. 选择美术 / 语音版本，点击 **启动棕色尘埃2**。

设置在下一次游戏启动时生效。

## 适配状态

主页面顶部会显示当前游戏版本的适配结果：

| 状态 | 含义 |
|---|---|
| 已适配 | 11 个 Hook + 2 个 `CensorshipManager` 字段全部就绪（13/13） |
| 未适配 | 已解析完成，但任意一项缺失 |
| 未初始化 | 还没有启动过游戏，或游戏版本已变化 |
| 进行中 | 模块正在解析当前版本 |

**关于 → Hook / 偏移报告** 中有每一项的详细结果。

## 构建

需要 JDK 17、Android SDK 36、NDK 27.3.13750724、Build Tools 36.0.0、CMake 3.22.1。

> 推荐使用 Temurin / OpenJDK 17。部分 GraalVM 发行版的 `jlink` 无法处理 Android 的 `core-for-system-modules.jar`。

### 本地构建

复制签名配置模板：

```bash
cp local.properties.example local.properties
```

在 `local.properties` 中填写 SDK 和签名信息：

```properties
sdk.dir=/path/to/Android/Sdk

KEYSTORE=/path/to/your.jks
KEY_ALIAS=your_alias
KEYSTORE_PASSWORD=your_store_password
KEY_PASSWORD=your_key_password
```

`local.properties` 已被 `.gitignore` 排除，不会提交。

调试构建：

```bash
./gradlew assembleDebug
```

Windows 使用：

```bat
gradlew.bat assembleDebug
```

输出：

```text
app/build/outputs/apk/debug/app-debug.apk
```

正式签名构建：

```bash
./gradlew assembleRelease -PversionName=1.0.0
```

输出：

```text
app/build/outputs/apk/release/app-release.apk
```

签名信息只存在于 `local.properties`，不会提交到仓库。

### 版本号

版本不写在 `build.gradle` 里，构建时传入：

```bash
./gradlew assembleRelease -PversionName=1.0.0
```

默认行为：

- `versionName`：`1.0.0 (20261206)`，日期取构建时的 UTC 日期
- `versionCode`：同一个日期，例如 `20261206`

也可以显式指定日期和 code：

```bash
./gradlew assembleRelease \
  -PversionName=1.0.0 \
  -PversionDate=20261206 \
  -PversionCode=20261206
```

不传 `versionName` 时使用 `0.0.0-dev`，适合本地和 PR 测试构建。

访问 Google Maven 较慢时，可以设置 `USE_ALIYUN=1` 使用阿里云镜像：

```bash
USE_ALIYUN=1 ./gradlew assembleRelease
```

### GitHub Actions

工作流分为两个 job：

- **build**：所有 push / PR 运行，构建 debug APK，完全不接触签名密钥
- **release**：只在推送 `v*` tag 时运行，构建未签名 release APK，再使用专门的签名 Action 签名

版本来源：

- 推送 tag `v1.0.0` → `1.0.0`
- 手动触发 `workflow_dispatch` → 使用输入的版本名
- 普通 push / PR → `0.0.0-dev`
- 日期使用构建时的 UTC 日期（如 `20261206`），同时作为 `versionCode`

release 签名使用 [`r0adkll/sign-android-release`](https://github.com/r0adkll/sign-android-release)，由它调用 Android SDK 的 `zipalign` / `apksigner`，而不是在仓库里维护自定义签名脚本。

在 GitHub 仓库的 `release` Environment 中添加 Secrets：

| Secret | 说明 |
|---|---|
| `KEYSTORE_BASE64` | keystore 文件的 Base64 |
| `KEYSTORE_PASSWORD` | keystore 密码 |
| `KEY_ALIAS` | key alias |
| `KEY_PASSWORD` | key 密码 |

建议同时为 `release` 环境配置 **Required reviewers**，避免任何人推送 tag 就能触发签名。

生成 Base64：

```bash
base64 -w0 your.jks > keystore.txt
```

签名流程：

- Gradle 先构建未签名 release APK
- 签名 Action 从 Secrets 读取 keystore 并完成签名
- 签名结束后删除临时 keystore
- 普通 push / PR 不会读取任何签名 Secret

## 项目结构

```text
app/src/main/java/moe/browndust2/auxiliary
├── core       常量、游戏版本
├── data       配置、状态缓存、Hook 报告模型
├── module     LSPosed 入口、JNI、配置 Provider
├── platform   Shizuku/SUI、语言、系统栏
├── service    状态 socket、快捷设置磁贴
└── ui         设置 / 关于 / 许可页面

app/src/main/cpp
├── module     Xposed 入口与 JNI
├── il2cpp     IL2CPP API 与 CensorshipManager 解析
├── runtime    RVA 缓存、状态报告、Spine / 语音 / 音频 / 剧情 Hook
└── core       日志、配置、进程状态
```

## 说明

- 模块不包含任何写死的 RVA；每次游戏版本变化都会重新解析并缓存。
- 适配结果通过本机回环 socket（`127.0.0.1:39765`）提供给设置页。
- 日志：`/data/user/0/com.neowizgames.game.browndust2/files/bda.log`。

## 致谢

- **BrowndustX / Synae**：PC 端功能设计与实现参考
- libxposed API / Service（Apache-2.0）
- Shizuku API / Provider（Apache-2.0）
- AndroidX Annotation（Apache-2.0）

## Wish Coding

本项目是一个 **wish coding** 项目：从功能需求、界面细节到调试过程，均通过自然语言描述驱动，由 AI 生成和修改代码，最后在 LSPosed 与 NPatch 真机环境中验证。

## 许可

本项目以 **GNU General Public License v2.0** 发布，完整条款见 [LICENSE](LICENSE)。

```text
Copyright (C) 2026 BDAuxiliary contributors
```

请自行承担使用风险，并遵守游戏服务条款。
