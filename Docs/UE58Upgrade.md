# UE 5.8 업그레이드 기록

원본: `E:\Unreal\UnrealTPS` (UE 5.5)

복사본: `E:\Unreal\UnrealTPS_5.8` (UE 5.8.2, CL 56702186)

복사본의 `UnrealTPS.uproject`를 열어 사용합니다. Git 브랜치는 `codex/upgrade-ue5.8`입니다. 원본의 미커밋 스킬·지역 작업과 Git 이력, 실제 `RPGProfile.sav`를 포함했습니다. 빌드·캐시·임시 작업 폴더와 테스트용 저장 파일은 복사하지 않았습니다. 빌드 결과는 5.8에서 새로 생성했습니다.

## 수정 내용

| 항목 | 처리 |
|---|---|
| 기존 MSVC 14.44.35207 | UE 5.8에서 컴파일러 결함으로 차단되는 버전입니다. 기존 VS 2022를 유지하고 `E:\Unreal\VS2026BuildTools`에 별도 Build Tools를 설치했습니다. 빌드에는 MSVC 14.50.35738을 사용합니다. |
| 프로젝트 버전 | `EngineAssociation`을 5.8로 변경했습니다. |
| 빌드 기본값 | 에디터·게임 Target을 `BuildSettingsVersion.V7`, `Unreal5_8` include 순서로 변경했습니다. |
| 입력 테스트 API | 폐기 예정인 `FInputKeyParams` 호출을 `FInputKeyEventArgs::CreateSimulated`로 변경했습니다. |
| 테스트 월드 종료 | 5.8에서 요구하는 `UWorld::EndPlay`를 명시적으로 호출하고, PIE 검증 대기에 제한시간을 추가했습니다. |
| VR 초기화 | 현재 TPS에서 사용하지 않는 OpenXR 플러그인을 복사본에서 비활성화해 VR 런타임 초기화 오류를 제거했습니다. |
| 맵·RPG 에셋 | 두 플레이 맵과 RPG 데이터·재질을 5.8 형식으로 다시 저장했습니다. 지역 생성 스크립트를 실행해 맵을 덮어쓰지는 않았습니다. |
| 오로라 구형 Rig 참조 | `Aurora_Skeleton`을 다시 저장해 더 이상 존재하지 않는 `Orion_Proto_Retarget` Rig 클래스 참조의 로딩 경고를 제거했습니다. |
| 적의 추가형 피격 애니메이션 | 현재 단일 애니메이션 재생 방식은 Additive 클립을 패키지에서 지원하지 않습니다. 해당 클립 재생을 차단하고 기존 이동 애니메이션과 피해 플래시를 유지합니다. Additive 피격 동작 자체를 사용하려면 추후 AnimBP의 기본 포즈 합성이 필요합니다. |

## 검증

- Development Editor 빌드 성공.
- Windows Development 게임 실행 파일 빌드 성공.
- 최종 에셋 기준, 렌더링을 켠 에디터 자동 테스트 11개 통과(실패·미실행 0): `Saved/Automation/UE58_Final/index.json`.
- 추가형 피격 애니메이션 처리 수정 후 스킬 전투 PIE 재검증 통과: `Saved/Automation/UE58_HitFinal/index.json`. 해당 애니메이션 경고가 사라진 것을 확인했습니다.
- Windows Development 쿠킹·스테이징·패키징 성공. 실행 파일: `Saved/Packages/UE58/Windows/UnrealTPS.exe`.
- 패키지 실행 시 `RPG_Adventure`와 `RPGWorldGameMode` 로딩, 내비게이션 생성 및 실제 렌더링 확인. 벤치마크 450프레임 이후 정상 종료(종료 코드 0). 로그: `Saved/Logs/UE58_PackagedSmoke.log`.
- 패키지 실행 화면: `Saved/PackagedSmokeUser/Saved/Screenshots/Windows/HighresScreenshot00000.png`. 패키지 검증은 별도 UserDir와 테스트 저장 슬롯을 사용했습니다.
- 최종 전투 수정본을 패키지에 다시 반영한 뒤 재실행도 종료 코드 0으로 확인했습니다: `Saved/Logs/UE58_PackagedFinal.log`. 빌드된 실행 파일과 패키지 내부 실행 파일의 SHA-256도 일치합니다.
- 성장·보상·스태미나·스킬 습득과 강화·메뉴 입력·재시작 저장 복원·지역 이동·적 생성과 복귀·마을 부활 검증.
- 마을 플레이 화면: `Saved/Automation/RPGVillage.png`.
- 원본 Source·Config·Scripts·Docs의 파일 해시 변경 0개 확인.
- 원본과 복사본의 실제 `RPGProfile.sav` SHA-256 일치 확인. 테스트는 별도 `RPGTest_UE58_*` 슬롯을 사용했습니다.

5.8에서 다시 저장한 에셋을 5.5 원본에 덮어쓰면 안 됩니다. 원본으로 돌아갈 때는 원래 폴더의 프로젝트를 UE 5.5로 열면 됩니다.

테스트 보고서의 경고에는 의도적으로 손상·저장 실패를 유발한 저장 테스트와 에디터 내비게이션 초기화 경고가 포함됩니다. 현재 NVIDIA 드라이버에서는 엔진이 TSR 16비트 최적화를 비활성화한다는 경고도 있지만 렌더링 검증은 통과했습니다. 그래픽 드라이버는 변경하지 않았습니다.
