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
- **语音回退**：所选版本缺失时自动使用另一套语音资源
- **Spine 动画回退**：`_v2` / `_v3` 动画缺失时退回基础动画
- **运行状态**：显示游戏版本、适配状态和 Hook 报告
- **授权卡片**：显示并管理 Shizuku / SUI / root 授权
- **隐藏桌面图标**：可从模块入口或快捷设置磁贴重新打开

## 安装

1. 从 [Releases](https://github.com/KazamataNeriQwQ/BDAuxiliary/releases) 下载 APK。
2. 安装后启用模块：
   - **LSPosed**：启用 BDAuxiliary，作用域选择 `com.neowizgames.game.browndust2`
   - **NPatch**：按 NPatch 的模块流程导入并启用
3. 打开 BDAuxiliary，点击顶部授权卡片完成授权。
4. 选择美术 / 语音版本，点击 **启动棕色尘埃2**。

设置在下一次游戏启动时生效。

## 适配状态

| 状态 | 含义 |
|---|---|
| 已适配 | 全部 Hook 和字段都正常 |
| 未适配 | 有项目缺失，功能可能不完整 |
| 未初始化 | 还没有启动过当前版本的游戏 |
| 进行中 | 正在解析当前游戏版本 |

**关于 → Hook / 偏移报告** 可以查看详细结果。

## 从源码构建

需要 JDK 17、Android SDK 36、NDK 27.3.13750724、Build Tools 36.0.0、CMake 3.22.1。

```bash
cp local.properties.example local.properties
```

填写 SDK 与签名信息：

```properties
sdk.dir=/path/to/Android/Sdk

KEYSTORE=/path/to/your.jks
KEY_ALIAS=your_alias
KEYSTORE_PASSWORD=your_store_password
KEY_PASSWORD=your_key_password
```

构建：

```bash
./gradlew assembleDebug
./gradlew assembleRelease -PversionName=1.0.0
```

输出：

```text
app/build/outputs/apk/debug/app-debug.apk
app/build/outputs/apk/release/app-release.apk
```

版本号不写死：

- `-PversionName=1.0.0` 指定版本名
- 日期默认取构建时的 UTC 日期，作为 `versionCode`
- 也可用 `-PversionDate=20261206`、`-PversionCode=20261206` 覆盖

Windows 使用 `gradlew.bat`。

## 在 Fork 中使用 GitHub Actions

### 1. 启用 Actions

Fork 后进入仓库的 **Actions** 页面，点击启用 workflow。

### 2. 配置签名（发布 Release 时需要）

在 **Settings → Environments** 新建环境：

```text
release
```

添加 Secrets：

| Secret | 内容 |
|---|---|
| `KEYSTORE_BASE64` | keystore 文件的 Base64 |
| `KEYSTORE_PASSWORD` | keystore 密码 |
| `KEY_ALIAS` | key alias |
| `KEY_PASSWORD` | key 密码 |

生成 Base64：

```bash
base64 -w0 your.jks > keystore.txt
```

建议给 `release` 环境开启 **Required reviewers**，并限制只允许 `v*` tag 部署。

### 3. 构建测试 APK

进入 **Actions → Build → Run workflow**，填写版本名（例如 `1.0.0`），运行结束后在 artifact 中下载：

```text
BDAuxiliary-debug
```

普通 push / PR 也会自动构建 debug 包，不需要签名密钥。

### 4. 发布 Release

打 tag 并推送：

```bash
git tag v1.0.0
git push origin v1.0.0
```

workflow 会：

1. 从 tag 读取版本名
2. 构建未签名 release APK
3. 使用 `release` 环境中的密钥签名
4. 创建 GitHub Release

没有配置签名 Secrets 时，release job 会失败；只使用 debug artifact 则不受影响。

> Fork 构建的 APK 使用你自己的签名，不能直接覆盖官方版本安装。

## 许可

本项目以 **GNU General Public License v2.0** 发布，完整条款见 [LICENSE](LICENSE)。

```text
Copyright (C) 2026 BDAuxiliary contributors
```

## 致谢

- **BrowndustX / Synae**：PC 端功能设计与实现参考
- libxposed API / Service（Apache-2.0）
- Shizuku API / Provider（Apache-2.0）
- AndroidX Annotation（Apache-2.0）
