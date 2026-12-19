# KEYLESS 0.6.2 · Direct bypass

- Bypass를 켜거나 Reduction을 0%로 내리면 입력을 바꾸지 않고 바로 출력합니다. 처리기와 VST3의 지연 보고도 0샘플로 변경합니다.
- 다시 켤 때 이전 오디오와 대기 중이던 이벤트를 비우고 이미 학습한 프로파일을 유지합니다. 전환 중인 학습은 취소합니다.
- 48 kHz에서 Low latency는 1,280샘플, Quality는 1,408샘플입니다. 실시간 전환 시 짧은 공백이 생길 수 있습니다. 전체 장치 지연은 호스트 버퍼와 다른 플러그인에도 영향을 받습니다.
- Linux x86-64에서 VST3와 Standalone을 시험했습니다. 네이티브 VST3 검사에서 재생 중 모드 전환, Bypass, Reduction 0%, 재활성화의 보고값과 실측값이 일치했습니다. Pedalboard의 지연 캐시는 활성 모드에서도 0으로 표시되어 네이티브 결과를 기준으로 삼았습니다. macOS·Windows 및 실물 마이크는 이 환경에서 검증하지 않았습니다.

설치할 때는 INSTALL.md를 확인하세요.

GNU AGPLv3. The corresponding KEYLESS project source, build scripts and model training code are included in Source. The build downloads hash-pinned JUCE and RNNoise releases. See LICENSE and licenses for terms.
