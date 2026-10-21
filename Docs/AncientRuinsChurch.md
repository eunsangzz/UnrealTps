# Ancient Ruins 성당 배치

`DesignElderboomRuins.py`는 Elderboom 샘플 맵의 세 탑 성당을 `RPG_Adventure` 고대 유적 구역에 배치한다. 원본 조립체 173개 부품과 액터별 재질을 읽어 1.4배 크기로 옮긴다. 성당 중심은 `(13950,2450)`cm이며 입구를 주 통로가 있는 남쪽으로 회전했다. 원본 에셋과 샘플 맵은 수정하지 않는다.

성당 앞 석재 마당, 열린 벽체 40개, 비석 16개와 벤치, 잔디 3종 2,965개·꽃 26개를 추가한다. 기존 도형으로 만든 기둥·아치·기념물 51개를 교체한다. 새 정적 메시 액터 285개는 `EV_Ruins_` 접두사와 `ElderboomRuins` 폴더로 관리한다. 성당과 비석에 겹치는 기존 나무 4그루만 주변으로 옮기고 크기·회전은 유지한다.

주 통로와 성당 앞마당, 비석 구역에는 풀을 비워 이동 공간을 확보한다. 건물 내부는 열지 않으며 신랑과 탑에 단순 충돌 박스를 둔다. 풀은 별도 프로젝트 소유 `FT_EV_Ruins_*` 타입을 이용한 Native Foliage 인스턴스다. 충돌·내비게이션 기여·그림자를 끄고 50–70m 거리 컬링을 설정한다. 풀의 잘못 보이는 원거리 빌보드 대신 기존에 축소된 lod1 메시를 사용한다.

마을·초원과 기존 게임플레이 액터 733개의 변환·메시·재질·충돌을 비교해 보존한다. 기존 마을 식생 5,296개는 개수와 모든 인스턴스 변환을 비교한다. PlayerStart, 지역 3개, 적 스폰 12개, 미라와 약초, `(16000,0,55)`의 보스 포털은 그대로다. 시작 맵과 보스 귀환 맵은 `RPG_Adventure`이며 별도 보스 맵과 게임 코드는 수정하지 않는다. 마을 재생성 스크립트도 `EV_Ruins_` 액터를 보존한다.

## 생성 및 복구

UE 5.8 PythonScript commandlet으로 `Scripts/DesignElderboomRuins.py`를 실행한다. `-EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities`가 필요하다. 현재 시작 맵을 백업한 뒤 `/Game/Maps/RPG_Adventure_Church_Work`에 결과를 저장한다. 이 스크립트는 시작 맵을 직접 덮어쓰지 않는다. 변경 보고서와 원본 해시는 `Saved/RuinsChurchReport.json`에 저장한다.

적용 전 백업: `Saved/Backups/ElderboomRuinsChurch_20260922_120255/RPG_Adventure.umap`.
원본 SHA-256: `B4506B18A5EA7683C92755355FCE8289048D8838E642943EFF5FB8720F7A57A6`.
복구 시 에디터를 닫고 백업을 `Content/Maps/RPG_Adventure.umap`에 복사한다.

## 플레이 검증

`Scripts/ValidateRuinsChurch.py`는 렌더링 에디터의 `-ExecutePythonScript`로 실행하며 고유한 `-RPGTestSaveSlot=RPGTest_<이름>`이 필요하다. 마을 → 성당, 다리 → 포털, 비석 구역 접근과 유적의 적 스폰 6곳 → 주 통로에 대한 내비게이션 경로를 검사한다. 초기 위치만 다리 동쪽으로 옮기며 이후에는 실제 이동 입력으로 성당 앞마당·비석 구역·포털·다리 귀환 경로를 걷는다. 이동 검증 중 플레이어는 무적이며 이 상태는 테스트 PIE 월드에만 적용한다.

보고서: `Saved/RuinsChurchWalkReport.json`.
화면: `Saved/Automation/RuinsChurchOverview.png`, `RuinsChurchPlayer.png`, `RuinsChurchCemetery.png`.

2026-09-22 결과: 내비게이션 경로 9개와 실제 이동 경유 지점 19개를 모두 통과했다. 원본 맵 해시가 백업 시점과 같은지 확인한 뒤 시작 맵으로 반영하고 다시 로드했다. 보호 액터 733개와 기존 식생의 모든 변환·설정이 유지되었고, 전체 액터 1,054개·성당 부품 173개·식생 8,287개를 확인했다. 반영 보고서는 `Saved/RuinsChurchPromoteReport.json`이다.

Python에서 내비게이션을 조회하는 검증 실행에는 NavigationSystem의 CDO 관련 handled ensure가 기록되었다. 경로 반환값과 실제 이동은 모두 통과했으며, 아래 게임플레이 회귀 검증은 기존 C++ 자동 테스트로 별도 실행한다. 숨긴 에디터 실행에서 측정한 틱 시간은 패키지 성능 수치로 사용하지 않는다.

최종 시작 맵에서 `UnrealTPS.World.PIERegions`와 `UnrealTPS.Boss.TravelRetryRewards` 모두 성공했다(실패·미실행 0). 지역 연결, 필드 AI 순찰·추격·복귀, 안전구역·회복·리스폰과 보스 입장·재시도·보상·마을 귀환을 확인했다. 기존 NPC Additive Idle, 초기 내비게이션과 렌더 스레드 경고가 남는다. 보고서는 `Saved/Automation/RuinsChurch/index.json`이며 사용자 프로필 대신 별도의 테스트 저장 슬롯을 사용했다.
