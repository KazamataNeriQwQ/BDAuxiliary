# BDAuxiliary

[![License: GPL v2](https://img.shields.io/badge/License-GPL_v2-blue.svg)](LICENSE)

[简体中文](README.zh-CN.md)

> **This is a wish coding project**: requirements were described in natural language,
> the code was generated with AI assistance, and then verified on real devices.

BrownDust II (Android) content-version module inspired by the PC project **BrowndustX**.

Tested with **LSPosed** and **NPatch**.

- Game version: 2.40.15
- ABI: arm64-v8a
- Android 8+

## Features

- **Art version**: Play Store / ONEstore / R18
- **Voice version**: Play Store / R18
- **Voice fallback**: automatically use the other voice set when the selected one is missing
- **Spine animation fallback**: fall back to base animations when `_v2` / `_v3` assets are missing

## Install

1. Download the APK from [Releases](https://github.com/KazamataNeriQwQ/BDAuxiliary/releases).
2. Enable the module:
   - **LSPosed**: enable BDAuxiliary and select `com.neowizgames.game.browndust2` in its scope
   - **NPatch**: import and enable it following NPatch's module flow
3. Open BDAuxiliary and grant Shizuku / SUI / root permission when prompted.
4. Choose the art / voice version and tap **Start BrownDust II**.

Settings take effect on the next game launch.

## Build from source

Requirements: JDK 17, Android SDK 36, NDK 27.3.13750724, Build Tools 36.0.0, CMake 3.22.1.

```bash
cp local.properties.example local.properties
```

Fill in the SDK path and signing information:

```properties
sdk.dir=/path/to/Android/Sdk

KEYSTORE=/path/to/your.jks
KEY_ALIAS=your_alias
KEYSTORE_PASSWORD=your_store_password
KEY_PASSWORD=your_key_password
```

Build:

```bash
./gradlew assembleDebug
./gradlew assembleRelease -PversionName=1.0.0
```

Outputs:

```text
app/build/outputs/apk/debug/app-debug.apk
app/build/outputs/apk/release/app-release.apk
```

Versions are not hard-coded:

- `-PversionName=1.0.0` sets the version name
- the build date (UTC) is used as `versionCode` by default
- override with `-PversionDate=20261206` and `-PversionCode=20261206`

On Windows use `gradlew.bat`.

## GitHub Actions on a fork

### 1. Enable Actions

Open the **Actions** tab in your fork and enable the workflow.

### 2. Configure signing (required for releases)

Create an environment named `release` under **Settings → Environments**, then add:

| Secret | Value |
|---|---|
| `KEYSTORE_BASE64` | Base64 encoding of the keystore |
| `KEYSTORE_PASSWORD` | keystore password |
| `KEY_ALIAS` | key alias |
| `KEY_PASSWORD` | key password |

Generate the Base64 value:

```bash
base64 -w0 your.jks > keystore.txt
```

It is recommended to enable **Required reviewers** and restrict deployments to `v*` tags.

### 3. Build a test APK

Go to **Actions → Build → Run workflow**, enter a version name (for example `1.0.0`), and download the artifact:

```text
BDAuxiliary-debug
```

Normal push / PR builds also produce a debug APK and never touch signing keys.

### 4. Publish a release

Create and push a tag:

```bash
git tag v1.0.0
git push origin v1.0.0
```

The workflow will:

1. read the version from the tag
2. build an unsigned release APK
3. sign it with the key from the `release` environment
4. create a GitHub Release

Without signing secrets the release job fails; the debug artifact is still usable.

> APKs built in a fork use your own signature and cannot update an official install.

## License

GNU General Public License v2.0. See [LICENSE](LICENSE).

```text
Copyright (C) 2026 BDAuxiliary contributors
```

## Credits

- **BrowndustX / Synae**: original PC feature design and implementation reference
- libxposed API / Service (Apache-2.0)
- Shizuku API / Provider (Apache-2.0)
- AndroidX Annotation (Apache-2.0)
