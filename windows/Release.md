## Windows 10/11 x64 공개 베타

[KEYLESS 설치 파일 받기](https://github.com/HelloBEATCoin/KEYLESS/releases/download/v0.6.2-win.1/KEYLESS-0.6.2-Windows-x64-Setup.exe) · [설치 및 사용 안내](https://github.com/HelloBEATCoin/KEYLESS/blob/main/INSTALL.md)

방송 마이크의 키보드 타건음을 줄이는 로컬 오디오 도구입니다. 기존 0.6.2와 같은 DSP를 쓰며 Windows 설치 방식만 변경했습니다.

- 설치 전 오디오 앱을 닫으세요. 기존 수동 설치본은 먼저 다른 폴더에 백업해 두세요.
- 설치 파일 하나로 VST3, 단독 실행 앱, 시작 메뉴 바로가기, 한국어 안내서와 소스 코드가 설치됩니다. 관리자 권한이 필요합니다.
- Windows 배포용 서명이 없는 테스트 빌드입니다. 알 수 없는 게시자 경고가 뜰 수 있습니다. 보안 설정을 끄지 마세요. PowerShell에서 Get-FileHash로 SHA256SUMS와 대조하고 출처가 불확실하면 실행하지 마세요.
- 48 kHz 전용입니다. 방송 연결은 직접 설정해야 합니다. OBS 전용 필터나 가상 마이크 드라이버는 포함하지 않습니다.
- 제거하려면 Windows 설정의 설치된 앱에서 KEYLESS를 선택하세요.

AGPL-3.0-only. Corresponding source and build scripts are in Source.zip in the installation directory and in the source archive below.
