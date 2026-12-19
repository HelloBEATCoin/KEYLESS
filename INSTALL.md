# KEYLESS 0.6.2 다운로드 및 설치

방송용 마이크의 타건음을 줄이는 로컬 CPU 플러그인입니다. **평소에는 Bypass를 켜고, 타건음 제거가 필요할 때만 Bypass를 끕니다.** 장치와 호스트의 샘플레이트를 48 kHz로 맞추세요. 처음에는 방송을 송출하지 않은 상태에서 헤드폰으로 확인하세요.

## Windows 10/11 x64 빠른 설치

**[설치 파일 다운로드](https://github.com/HelloBEATCoin/KEYLESS/releases/download/v0.6.2-win.1/KEYLESS-0.6.2-Windows-x64-Setup.exe)** · [릴리스와 SHA256SUMS](https://github.com/HelloBEATCoin/KEYLESS/releases/tag/v0.6.2-win.1)

1. 오디오 호스트와 실행 중인 KEYLESS를 종료하세요. 이전 ZIP에서 직접 복사한 `C:\Program Files\Common Files\VST3\KEYLESS.vst3` 또는 `C:\Program Files\KEYLESS` 폴더가 있으면 먼저 다른 곳에 백업한 뒤 원래 위치에서 옮겨 주세요. 설치 프로그램은 기존 수동 설치 폴더가 있으면 중단합니다.
2. 다운로드한 파일이 있는 폴더에서 PowerShell을 열어 `Get-FileHash .\KEYLESS-0.6.2-Windows-x64-Setup.exe`를 실행하고 위 릴리스의 SHA256SUMS와 대조하세요. 서명이 없는 베타라 게시자 확인 경고가 뜰 수 있습니다. 값이 다르거나 출처가 불분명하면 실행하지 마세요. 보안 기능을 끄지 마세요.
3. 설치 파일을 실행하고 관리자 권한으로 설치하세요. VST3와 단독 실행 앱, 한국어 도움말, 소스가 함께 설치됩니다. 설치 후 시작 메뉴에서 KEYLESS를 검색하거나 VST3 호스트에서 플러그인을 다시 검색하세요. ZIP을 추가로 설치할 필요는 없습니다.
4. 연결은 아래 **3. 마이크와 방송 연결**을 참고하세요. 설치만으로 Windows 기본 마이크나 OBS 입력은 달라지지 않습니다.
5. 제거할 때는 호스트와 앱을 닫고 Windows 설정 → 앱 → 설치된 앱(또는 앱 및 기능) → KEYLESS → 제거를 선택하세요.

## 1. 수동 설치용 ZIP 선택

개인 GitHub 저장소 HelloBEATCoin/KEYLESS에서 **Releases → v0.6.2 → Assets**에 올라온 파일을 확인하세요. 릴리스가 없거나 해당 운영체제 파일이 없다면 아직 그 빌드가 공개되지 않은 상태입니다. GitHub의 자동 생성 Source code는 설치 파일이 아닙니다.

| 환경 | 빌드 파일명 | 구성 |
|---|---|---|
| Apple Silicon Mac | KEYLESS-0.6.2-macOS-arm64.zip | AU, VST3, Standalone |
| Windows 64비트 | KEYLESS-0.6.2-Windows-x64.zip | VST3, Standalone |
| Linux x86-64 | KEYLESS-0.6.2-Linux-x86_64.zip | VST3, Standalone |

다운로드한 파일의 SHA-256을 같은 릴리스의 SHA256SUMS와 대조합니다. macOS는 터미널에서 `shasum -a 256 파일명.zip`, Windows는 PowerShell에서 `Get-FileHash 파일명.zip`, Linux는 `sha256sum 파일명.zip`을 사용합니다. 값이 다르면 설치하지 마세요.

## 2. 설치

호스트 프로그램을 종료하고 ZIP을 풉니다. 기존 버전이 있다면 별도 위치에 백업하세요. 플러그인 번들은 폴더 안의 파일을 꺼내지 않고 통째로 복사합니다.

### macOS · Apple Silicon

Finder에서 **이동 → 폴더로 이동**을 선택합니다. 단축키는 Shift + Command + G입니다. 아래 경로의 마지막 폴더가 없으면 만듭니다.

| 설치 항목 | 복사 위치 |
|---|---|
| KEYLESS.vst3 | `~/Library/Audio/Plug-Ins/VST3/` |
| KEYLESS.component | `~/Library/Audio/Plug-Ins/Components/` |
| KEYLESS.app | `/Applications/` |

사용할 형식만 설치하면 됩니다. Apple Silicon 기본 실행을 사용하세요. 이 개발 빌드는 Apple 공증 및 배포용 서명을 받지 않았습니다. macOS가 실행을 차단하면 보안 설정을 해제하지 말고 README의 로컬 빌드 방법을 사용하세요. Standalone에서 마이크 입력을 사용할 경우 마이크 접근을 허용합니다.

### Windows x64 · ZIP으로 직접 설치하는 경우만

1. `KEYLESS.vst3`를 `C:\Program Files\Common Files\VST3\`에 복사합니다. 관리자 권한이 필요할 수 있습니다.
2. 단독 실행은 `KEYLESS.exe`를 개인 프로그램 폴더에 복사해 실행합니다. 서명된 설치 프로그램은 제공하지 않습니다.
3. 호스트에서 VST3 플러그인을 다시 검색합니다.

### Linux x86-64

`KEYLESS.vst3`를 `~/.vst3/`에 복사합니다. 단독 실행 파일이 있는 폴더에서 아래 명령을 실행합니다.

```sh
chmod +x KEYLESS
./KEYLESS
```

Linux 배포판에 따라 시스템 라이브러리 버전이 다를 수 있습니다. 실행이 안 되면 README의 소스 빌드를 이용하세요.

## 3. 마이크와 방송 연결

1. VST3 또는 AU 지원 호스트의 마이크 트랙에 KEYLESS를 한 번만 삽입합니다. 압축기·리미터 앞에서 시험합니다. Standalone은 오디오 설정에서 입력 장치와 출력 장치를 직접 지정합니다. 처음에 음소거되어 있으면 헤드폰을 연결하고 볼륨을 낮춘 뒤 `Unmute Input`을 누르거나 설정에서 `Mute audio input`을 해제하세요.
2. 방송 프로그램이 해당 형식을 지원하지 않으면 호스트의 처리된 출력을 오디오 인터페이스의 루프백 또는 가상 오디오 장치로 보내고 방송 프로그램의 마이크 입력으로 지정합니다. 이 패키지에는 OBS 전용 필터 및 VST2가 없습니다.
3. 원본 마이크가 방송 믹스에 중복으로 들어가지 않도록 확인합니다. 모니터에 울림이 생기면 원음과 처리음이 동시에 들어오는지 먼저 확인하세요.

## 4. 사용과 지연 확인

| 원하는 상태 | 설정 | 플러그인 추가 지연 |
|---|---|---:|
| 원음 직통 | Bypass 켜기 또는 Reduction 0% | 0샘플 |
| 저지연 억제 | Bypass 끄기, Reduction 0% 초과, Low latency | 1,280샘플 · 26.67 ms |
| 음질 우선 | Bypass 끄기, Reduction 0% 초과, Quality | 1,408샘플 · 29.33 ms |

- **직통 확인** — 플러그인 안의 Bypass를 켜고 하단에 `DIRECT / 0 samples / 0.00 ms`가 표시되는지 봅니다. Profile off는 개인화만 해제하고 기본 억제는 계속합니다. 타이핑을 멈춰도 활성 모드의 지연은 유지됩니다.
- **개인화** — Bypass를 끄고 Reduction을 올린 뒤 Learn을 누릅니다. 말이나 배경 음악 없이 약하게 8초, 평소처럼 9초, 강하게 8초 타건합니다. 학습 중에는 지연된 원음이 출력됩니다. 학습 중 Bypass를 켜면 학습이 취소됩니다. 완료한 프로파일은 Bypass 전환 후에도 유지되며 Forget으로 지울 수 있습니다. 새 인스턴스에서는 다시 학습합니다.
- **연결 선택** — 우선 Auto를 사용합니다. macOS와 Windows에서는 필요할 때만 Connect를 누릅니다. 0.7.1 프리뷰에서는 평소처럼 타이핑하면 자동 동기화되고 창을 닫아도 연결이 유지됩니다. 이전 버전은 Calibrate에서 9회 측정합니다. 연결 시 시스템 전체의 키 활동 시점만 감지합니다. Bypass와 별개로 감지를 중단하려면 Disconnect를 누릅니다.
- **방송 전 확인** — Listen removed로 제거되는 소리를 확인하고 음성이 섞이면 Reduction을 낮춥니다. 방송 전 Listen removed를 끄세요. 회의나 방송 중 전환은 말 사이의 정적에서 하세요. 지연이 바뀔 때 짧은 공백이나 시간축 변화가 생길 수 있습니다.

## 5. 문제 해결과 제거

- 하단이 0인데도 지연이 느껴지면 인터페이스 버퍼, 다른 플러그인, 루프백과 호스트 지연 보정을 확인하세요. 일부 호스트는 재생을 정지하고 다시 시작하거나 플러그인을 다시 로드해야 바뀐 지연을 반영합니다. 필요하면 플러그인을 트랙에서 제거해 비교하세요.
- `48 kHz required`가 보이면 장치와 호스트를 모두 48 kHz로 바꾸세요. 다른 샘플레이트에서는 억제가 작동하지 않습니다.
- 학습이 실패하면 입력 클리핑과 마이크 거리를 확인하고 최소 15회 이상 분명하게 타건하세요.
- ZIP으로 수동 설치한 경우에만 호스트를 종료하고 위에서 직접 복사한 KEYLESS 번들과 실행 파일만 제거하세요.

## 소스와 라이선스

KEYLESS 0.6.2는 AGPLv3로 공개합니다. 배포 ZIP의 Source 폴더에 프로젝트 소스와 빌드 방법이 있습니다. 소스 ZIP만 받은 경우 README.md의 운영체제별 절차로 먼저 빌드하세요.
