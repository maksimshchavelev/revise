# What is Revise?

Revise is a spaced-repetition app based on Qt 6, developed from scratch and inspired by Anki.

# Building Revise on Linux

The Qt toolchains described below are built on Linux (Ubuntu/Debian) with **Qt 6.12.0**. The Linux Desktop toolchain
uses **GCC 14**. The Android toolchain uses **Android NDK 27.2.12479018**, with **Clang 18.0.3** targeting
`aarch64-linux-android`.

## Prerequisites

Install the build tools and development dependencies. Qt WebEngine is built separately and additionally requires Node.js
20 or newer, Python `html5lib`, Bison, Flex, GPerf, NSS, Mesa, DBus, Fontconfig, and X11/XCB development headers.

```bash
sudo apt update
sudo apt install build-essential gcc-14 g++-14 cmake ninja-build pkg-config \
    python3 python3-html5lib nodejs bison flex gperf perl git wget xz-utils \
    openjdk-21-jdk libgl1-mesa-dev libgbm-dev libdrm-dev libfontconfig1-dev \
    libfreetype-dev libgtk-3-dev libdbus-1-dev libnss3-dev libssl-dev \
    libasound2-dev libx11-dev libx11-xcb-dev libxcb-cursor-dev libxcb-glx0-dev \
    libxcb-icccm4-dev libxcb-image0-dev libxcb-keysyms1-dev libxcb-randr0-dev \
    libxcb-render-util0-dev libxcb-shape0-dev libxcb-shm0-dev libxcb-sync-dev \
    libxcb-util-dev libxcb-xfixes0-dev libxcb-xkb-dev libxcb1-dev \
    libxcb-dri3-dev libxcomposite-dev libxcursor-dev libxdamage-dev libxext-dev \
    libxfixes-dev libxi-dev libxkbcommon-dev libxkbcommon-x11-dev libxkbfile-dev \
    libxrandr-dev libxrender-dev libxshmfence-dev libxss-dev libxtst-dev x11proto-dev \
    libatspi2.0-dev libpci-dev libcups2-dev
```

Qt WebEngine 6.140.0 requires Node.js 20 or newer. Some Ubuntu/Debian repositories provide an older `nodejs` package;
install a newer Node.js release if necessary.

Download and extract the Qt 6.12.0 sources:

```bash
mkdir -p "$HOME/src" "$HOME/build"
cd "$HOME/src"
wget -c https://download.qt.io/archive/qt/6.12/6.12.0/single/qt-everywhere-src-6.12.0.tar.xz
tar -xf qt-everywhere-src-6.12.0.tar.xz
```

Qt source directory: `~/src/qt-everywhere-src-6.12.0`.

## 1. Build Qt for Linux Desktop

The Desktop Qt installation prefix is **`/usr/local/Qt-6.12.0`**. Build the Qt modules used by Revise, but do not
include Qt WebEngine in this configure step: starting with Qt 6.12, WebEngine is a separate product and must be
downloaded and built separately.

The base Qt build uses GCC/G++ 14:

```bash
mkdir -p "$HOME/build/qt-6.12.0-desktop"
cd "$HOME/build/qt-6.12.0-desktop"

"$HOME/src/qt-everywhere-src-6.12.0/configure" \
    -prefix /usr/local/Qt-6.12.0 \
    -release -opensource -confirm-license -nomake examples -nomake tests \
    -submodules qtbase,qtdeclarative,qtshadertools,qtwebview,qtwebchannel \
    -- -D CMAKE_C_COMPILER=/usr/bin/gcc-14 \
       -D CMAKE_CXX_COMPILER=/usr/bin/g++-14

cmake --build . --parallel
sudo cmake --install .
```

### Build Qt WebEngine separately

Qt WebEngine uses an independent version number starting with Qt 6.12. **Qt WebEngine 6.140.0 is compatible with Qt
6.12.0.** Download its source archive separately:

```bash
cd "$HOME/src"
wget -c https://download.qt.io/official_releases/qtwebengine/6.140/6.140.0/src/qtwebengine-everywhere-src-6.140.0.tar.xz
tar -xf qtwebengine-everywhere-src-6.140.0.tar.xz
```

Configure the WebEngine module against the already installed Desktop Qt. Use GCC/G++ 14 for this build as well:

```bash
mkdir -p "$HOME/build/qtwebengine-6.140.0"
cd "$HOME/build/qtwebengine-6.140.0"

CC=/usr/bin/gcc-14 CXX=/usr/bin/g++-14 \
    /usr/local/Qt-6.12.0/bin/qt-configure-module \
    "$HOME/src/qtwebengine-everywhere-src-6.140.0"

cmake --build . --parallel
sudo cmake --install .
```

Qt WebEngine is installed into the same prefix, `/usr/local/Qt-6.12.0`. On Linux, Qt WebView uses the Qt WebEngine
backend, so both the Qt WebView module and the separately built WebEngine backend are needed for desktop rendering.

### Qt modules used by Revise

| Qt source module / product | Qt modules and purpose                                                    |
|----------------------------|---------------------------------------------------------------------------|
| `qtbase`                   | Qt Core, Gui, Network, Sql, and Concurrent                                |
| `qtdeclarative`            | Qt Qml, Quick, and Quick Controls                                         |
| `qtshadertools`            | Shader tools required by the Qt Quick build                               |
| `qtwebview`                | Qt WebView API used by the application                                    |
| `qtwebchannel`             | Qt WebChannel integration for communication between C++ and web content   |
| `Qt WebEngine 6.140.0`     | Chromium-based desktop web rendering and the Qt WebView WebEngine backend |

## 2. Build Qt for Android (`arm64-v8a`)

Install Android SDK Platform 35, Build Tools 35.0.0, Platform Tools, and NDK 27.2.12479018 through Android Studio or
`sdkmanager`. Qt for Android requires JDK 21. The Android Qt build uses the NDK Clang toolchain (Clang 18.0.3,
`aarch64-linux-android`); do not use the Desktop GCC compiler for this build.

Set the SDK location:

```bash
export ANDROID_SDK_ROOT="$HOME/Android/Sdk"
```

Install the SDK components if they are not already present:

```bash
"$ANDROID_SDK_ROOT/cmdline-tools/latest/bin/sdkmanager" \
    "platform-tools" "platforms;android-35" "build-tools;35.0.0" \
    "ndk;27.2.12479018"
```

Get the prebuilt OpenSSL 3 headers and Android libraries used by Qt's runtime TLS backend:

```bash
git clone --depth 1 https://github.com/KDAB/android_openssl.git "$HOME/src/android_openssl"
```

The host Qt installation at `/usr/local/Qt-6.12.0` must be the Linux Desktop build from Section 1. It provides the host
tools required for Android cross-compilation.

```bash
mkdir -p "$HOME/build/qt-6.12.0-android-arm64-v8a"
cd "$HOME/build/qt-6.12.0-android-arm64-v8a"

"$HOME/src/qt-everywhere-src-6.12.0/configure" \
    -prefix /usr/local/Qt-6.12.0-android-arm64-v8a \
    -qt-host-path /usr/local/Qt-6.12.0 \
    -android-abis arm64-v8a \
    -android-sdk "$ANDROID_SDK_ROOT" \
    -android-ndk "$ANDROID_SDK_ROOT/ndk/27.2.12479018" \
    -android-javac-source 17 -android-javac-target 17 \
    -release -opensource -confirm-license -nomake examples -nomake tests \
    -submodules qtbase,qtdeclarative,qtshadertools,qtwebview,qtwebchannel \
    -openssl-runtime -no-feature-backtrace \
    -- -D OPENSSL_ROOT_DIR="$HOME/src/android_openssl/ssl_3" \
       -D QT_INSTALL_CONFIG_INFO_FILES=ON

cmake --build . --parallel
sudo cmake --install .
```

Android uses the operating system's WebView, so Qt WebEngine is **not** built for Android. The application targets *
*Android 11 / API 30 or newer** (`QT_ANDROID_MIN_SDK_VERSION=30`, compile SDK 35). `-no-feature-backtrace` disables Qt's
legacy `execinfo` backtrace implementation; the NDK libc++ toolchain used here does not provide a usable
`std::stacktrace` implementation.

## 3. Build Revise

### CMake options

These options control which parts of Revise are built and how the application is identified:

| Option                    | Default | Meaning                                                                                               |
|---------------------------|--------:|-------------------------------------------------------------------------------------------------------|
| `REVISE_BETA_BUILD`       |   `OFF` | Marks the build as an early-access beta build.                                                        |
| `REVISE_WIN32_EXECUTABLE` |    `ON` | On Windows, builds Revise as a GUI-subsystem executable rather than a console application.            |
| `REVISE_BUILD_TESTS`      |   `OFF` | Adds the project's test suite to the build. Enable it to build and run tests.                         |
| `REVISE_BUILD_APP`        |    `ON` | Builds the Revise application executable. Disable it to build the supporting modules without the app. |

### Linux Desktop

The Desktop Qt installation is `/usr/local/Qt-6.12.0`:

```bash
cmake -S . -B build/desktop -GNinja \
    -DCMAKE_PREFIX_PATH=/usr/local/Qt-6.12.0 \
    -DQt6_ROOT=/usr/local/Qt-6.12.0 \
    -DCMAKE_C_COMPILER=/usr/bin/gcc-14 \
    -DCMAKE_CXX_COMPILER=/usr/bin/g++-14

cmake --build build/desktop --parallel
```

Build the Linux AppImage:

```bash
cmake --build build/desktop --target appimage --parallel
```

### Android (`arm64-v8a`)

Set the signing variables in the build environment. Keep the keystore and passwords out of version control:

```bash
export QT_ANDROID_KEYSTORE_PATH="$HOME/path/to/release.keystore"
export QT_ANDROID_KEYSTORE_ALIAS="your-key-alias"
export QT_ANDROID_KEYSTORE_STORE_PASS="your-store-password"
export QT_ANDROID_KEYSTORE_KEY_PASS="your-key-password"
```

Configure and build the APK:

```bash
cmake -S . -B build/android -GNinja \
    -DCMAKE_PREFIX_PATH=/usr/local/Qt-6.12.0-android-arm64-v8a \
    -DCMAKE_TOOLCHAIN_FILE=/usr/local/Qt-6.12.0-android-arm64-v8a/lib/cmake/Qt6/qt.toolchain.cmake \
    -DANDROID_SDK_ROOT="$ANDROID_SDK_ROOT" \
    -DANDROID_NDK_ROOT="$ANDROID_SDK_ROOT/ndk/27.2.12479018" \
    -DANDROID_ABI=arm64-v8a \
    -DANDROID_PLATFORM=android-30 \
    -DQT_ANDROID_SIGN_APK=ON

cmake --build build/android --target apprevise_make_apk --parallel
```

The Android Qt toolchain selects NDK Clang 18.0.3 for the `aarch64-linux-android` target. Do not pass the Desktop GCC
compiler options to this build.

### Windows Portable package

Build the portable package from a Windows build environment:

```bash
cmake --build build --target portable --parallel
```

## References

- [Qt 6.12 — Linux build](https://doc.qt.io/qt-6/linux-building.html) · [Linux requirements](https://doc.qt.io/qt-6.12/linux-requirements.html)
- [Qt WebEngine separate release model](https://www.qt.io/blog/new-release-cadence-for-qt-webengine-and-qt-pdf)
- [Qt WebEngine 6.140.0 release notes and Qt compatibility](https://code.qt.io/cgit/qt/qtreleasenotes.git/about/qtwebengine/6.140.0/release-note.md)
- [Qt WebEngine 6.140.0 source archive](https://download.qt.io/official_releases/qtwebengine/6.140/6.140.0/src/qtwebengine-everywhere-src-6.140.0.tar.xz)
- [Qt WebEngine platform notes](https://doc.qt.io/qtwebengine/qtwebengine-platform-notes.html) · [Qt WebView](https://doc.qt.io/qt-6.12/qtwebview-index.html)
- [Qt 6.12 — Android build](https://doc.qt.io/qt-6.12/android-building.html) · [Android OpenSSL](https://doc.qt.io/qt-6/android-openssl-support.html)
- [KDAB — android_openssl](https://github.com/KDAB/android_openssl)

## Third-party libraries

In addition to Qt, the project uses:

- [zstd](https://github.com/facebook/zstd)
- [QuaZip](https://github.com/stachenov/quazip)

## License

This project is licensed under the [GNU GPLv3](LICENSE).
