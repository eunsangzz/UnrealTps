# RPG 인터페이스

2026년 12월 14일 Fab 라이브러리에 무료로 등록한 두 팩을 사용한다. 원본 패키지는 프로젝트에 넣지 않고 필요한 PNG만 Unreal 텍스처로 가져왔다.

| 팩 | 제작자 | 사용 범위 |
| --- | --- | --- |
| [Fantasy RPG UI Kit — Free](https://www.fab.com/listings/dbab61e1-4de7-4b44-a3f7-67211e0cf8ea) | Filbert Games | 창과 버튼, 게이지, 슬롯, 상태 아이콘 21개 |
| [Refined Free Ice Magic Skills](https://www.fab.com/listings/df8781eb-9ffc-4cf0-8d2f-c8effb906841) | BITTI Studio | 002 빙결 돌진, 008 서리 폭발, 005 얼음 장벽, 011 영원한 겨울 |

이용 조건은 각 상품 페이지와 [Fab 표준 라이선스](https://www.fab.com/eula)에서 확인한다. 원본 파일과 추출된 리소스를 별도 에셋 팩으로 재배포하지 않는다.

## 프로젝트 구성

- `/Game/RPG/UI/Fab`에 UI 그룹, UserInterface2D 압축, sRGB, 밉맵 없음으로 저장했다. 패키징 경로는 `Config/DefaultGame.ini`에 있다.
- `URPGUIStyle`의 기본 객체가 텍스처 참조와 버튼 스타일을 유지한다. 창 프레임 크기를 바꿀 때는 Slate 장비 창과 UMG 스탯·스킬 창이 공유하는 `FrameScale`을 조정한다.
- `ATPSHUD`는 체력, 스태미나, 경험치, 퀘스트, 보스 예고와 스킬 재사용 시간을 그린다. 1~4번 미습득 스킬에는 열쇠가 표시된다. 메뉴가 열리면 전투 HUD가 숨겨진다.
- C로 스탯, K로 스킬, P로 장비, I로 가방을 열 수 있다. 장비와 가방은 동시에 열 수 있다. 대장장이 앞에서 F로 제작과 강화를 확인한다.

## 화면 확인

에디터 타깃을 빌드한 후 `UnrealEditor-Cmd.exe`에 프로젝트 경로와 다음 인수를 전달한다.

```text
/Game/Maps/RPG_Adventure -game -RenderOffscreen -windowed -ForceRes -ResX=1600 -ResY=900 -RPGTestSaveSlot=RPGTest_FabPreview -ExecCmds="Automation RunTests UnrealTPS.UI.GamePreview" -TestExit="Automation Test Queue Empty" -unattended -nosound
```

테스트는 브러시의 텍스처 연결과 UI 그룹, 메뉴 전환을 검사한다. `Saved/Automation`에 FabHUD, FabSkills, FabStats, FabEquipment PNG가 저장된다. 보스 예고는 `UnrealTPS.Boss.VisualArena`, 제작과 강화는 `UnrealTPS.Equipment.PIEFlow` 에디터 테스트로 확인한다.
