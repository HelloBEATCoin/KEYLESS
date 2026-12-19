# [Windows 0.7.0 시험판 안내](PREVIEW.md)

아래 0.6.2 다운로드는 이전 공개 버전입니다. 0.7은 preview/0.7 브랜치의 Actions 산출물에서 받으세요.

# KEYLESS 0.6.2

방송 마이크에 들어온 키보드 소리를 줄이는 48 kHz 모노·스테레오 플러그인입니다. 개인화한 96대역 GRU와 기본 RNNoise 처리를 로컬 CPU에서 실행합니다. 실행 중 외부 AI 서비스나 GPU가 필요하지 않습니다.

**[Windows x64 설치 파일](https://github.com/HelloBEATCoin/KEYLESS/releases/download/v0.6.2-win.1/KEYLESS-0.6.2-Windows-x64-Setup.exe)** · [SHA-256 및 릴리스 정보](https://github.com/HelloBEATCoin/KEYLESS/releases/tag/v0.6.2-win.1) · [다운로드 및 설치 가이드](INSTALL.md) · [변경 사항](RELEASE.md) · [엔진 구성](ENGINE.md)

Windows 10/11 x64용 공개 베타입니다. 설치 파일 하나로 VST3와 단독 실행 앱을 설치합니다. 배포용 서명은 없으며 방송 프로그램 연결은 직접 설정합니다.

![KEYLESS 직통 모니터링 화면](reports/KEYLESS_Direct.png)

**사용하지 않을 때는 Bypass를 켜세요.** 플러그인 하단의 DIRECT는 0샘플 직통 상태를 뜻합니다. 다시 사용하려면 Bypass를 끄고 Reduction을 0%보다 높게 설정하세요. Profile off는 기본 필터로 돌아가는 기능입니다. 처리 중에는 타건을 기다리는 구간에도 지연이 유지됩니다.

| 상태 | 플러그인 지연 |
|---|---:|
| Bypass 켜기 또는 Reduction 0% | 0 ms |
| Low latency | 26.67 ms |
| Quality | 29.33 ms |

## 소스에서 빌드

CMake 3.22 이상과 C++20 컴파일러를 사용합니다. 최초 구성 시 JUCE 8.0.6과 RNNoise 0.1을 다운로드하고 SHA-256을 검사합니다. 학습된 가중치는 포함되어 있습니다.

### macOS

Xcode와 CMake를 설치한 뒤 터미널에서 압축을 푼 프로젝트 폴더로 이동해 실행합니다.

```sh
bash macos.sh
open out-mac/Keyless_artefacts/Release
```

현재 Mac 아키텍처용 AU, VST3, Standalone을 빌드하고 로컬 임시 서명과 자체 검사를 실행합니다. 빌드가 끝나면 INSTALL.md에 따라 원하는 형식을 복사하세요.

### Windows

Visual Studio 2022의 C++ 데스크톱 개발 도구, C++ Clang 도구(ClangCL)와 CMake를 설치한 뒤 PowerShell에서 실행합니다.

```powershell
.\windows.ps1
```

설치 파일을 만들려면 Git으로 받은 깨끗한 작업 폴더에서 Inno Setup 6 설치 후 `./windows/package.ps1`을 실행하세요. 컴파일러가 없으면 빌드 스크립트가 Chocolatey로 설치를 시도합니다. 설치 파일은 `dist`에 생성되며 소스는 Git HEAD에서 포함됩니다.

출력 폴더는 `out-msvc/Keyless_artefacts/Release`입니다.

### Linux

Debian 계열에서 C++ 빌드 도구와 CMake 외에 ALSA, Fontconfig, FreeType, X11, Xext, Xinerama, Xrandr, Xcursor, XComposite, OpenGL 개발 패키지를 준비합니다. 패키지명 예시는 .github/workflows/release.yml에 있습니다.

```sh
cmake -S . -B out -DCMAKE_BUILD_TYPE=Release
cmake --build out --parallel 2
sh tests/native.sh
mkdir -p out/check
(cd out/check && ../Keyless_artefacts/Release/Standalone/KEYLESS --self-test)
python3 tests/privacy.py
python3 package.py out Linux-x86_64
```

플러그인은 `out/Keyless_artefacts/Release`, 압축 파일은 `dist`에 생성됩니다. 선택적인 Python 시험은 NumPy와 Pedalboard를 사용합니다. 이전 단계의 비교 시험에 필요한 원본 오디오 데이터는 포함하지 않습니다.

## 릴리스 관리

GitHub Actions의 KEYLESS build and release는 수동 실행입니다. 기본값은 운영체제별 빌드와 아티팩트 생성입니다. 공개 배포 권리를 확인한 뒤 main에서 publish를 선택하면 세 빌드가 모두 성공한 경우에만 v0.6.2 사전 릴리스를 만듭니다. Mac 빌드는 Apple 공증을 받지 않았고 Windows 배포용 서명도 없습니다.

## 개인정보와 의존성

원본 음성과 입력 키 내용을 저장하지 않습니다. Learn의 개인 프로파일은 메모리에만 있고 Forget으로 삭제합니다. Keyboard Sync는 선택 사항이며 연결 중에는 시스템 전체의 타건 활동 시점만 감지합니다. 호스트 녹음 기능은 별개입니다. 의존성 라이선스는 licenses 폴더를 참고하세요.

## 프로젝트 라이선스

KEYLESS의 자체 소스 코드와 모델 가중치는 GNU Affero General Public License v3.0 (AGPL-3.0-only)으로 공개합니다. [라이선스 전문](LICENSE)이 포함되어 있습니다. 제3자 구성 요소는 각자의 라이선스를 유지합니다. JUCE는 AGPLv3 경로를 사용하며 포함된 VST3 SDK는 GPLv3 경로를 사용합니다. 배포 ZIP의 Source 폴더에서 해당 버전의 프로젝트 소스, 모델 학습 코드와 빌드 설정을 확인할 수 있습니다.
