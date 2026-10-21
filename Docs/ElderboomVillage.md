# ElderboomVillage 마을 적용

`/Game/Maps/RPG_Adventure`의 마을은 Elderboom 데모의 두 가지 주택 조립체(40개·28개 부품)를 사용한 주택 4동과 돌담 마당으로 구성한다. 중앙에는 지붕이 있는 우물과 벤치를 두고, 각 마당에는 대장간 소품·건초와 물통·장작·꽃밭을 나눠 배치한다. 원본 데모와 에셋은 수정하지 않는다.

주택 중심은 `(-1250,1660)`, `(850,1750)`, `(-1250,-1750)`, `(850,-1700)`cm다. 네 마당의 돌담에는 폭 420cm의 입구를 두고 중앙길에서 약 200cm 폭의 흙길로 연결한다. 광장과 동쪽 출구를 비워 시작 위치 → 미라 → 사냥터 동선을 유지한다. 건물 내부는 이번 범위에 포함하지 않으며 단순 충돌 박스로 진입을 막는다. 장식의 세밀한 충돌은 끄고 담장과 큰 소품에만 단순 장애물을 둔다.

`Content/RPG/World/Elderboom`의 새 재질 3개는 에셋의 지면·석재 텍스처를 4m 단위 월드 좌표로 반복한다. 마을 지면과 길은 경계에서 기존 색으로 섞인다. 기존 조명과 마을 밖의 필드 배경은 유지한다.

## 보존한 기능

- 시작 맵과 보스 귀환 맵은 계속 `RPG_Adventure`다.
- `RPGWorldGameMode`, 안전구역 1개와 필드 2개, 적 스폰 12개, 미라·약초 6개, 보스 포털과 내비게이션의 배치를 유지했다.
- PlayerStart `(-650,-100,120)`과 미라 `(-250,-150,5)`를 유지해 기존 플레이 흐름과 저장을 재사용한다.
- 게임 코드, 입력, 공개 API, 사용자 저장 파일을 변경하지 않았다.

## 재생성 및 복구

에디터를 닫은 뒤 `Scripts/DesignElderboomVillage.py`를 UE 5.8 PythonScript commandlet으로 실행한다. `-EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities`가 필요하다. 결과는 `/Game/Maps/RPG_Adventure_Elderboom_Work`에 저장되며 실제 시작 맵을 덮어쓰지 않는다. 원본 에셋을 확인해 주택을 추출하므로 Elderboom 폴더가 필요하다. 초기 배치용 `ApplyElderboomVillage.py`는 상세 마을이 있는 경우 실행을 중단해 장식이 지워지는 것을 방지한다.

작업 맵의 플레이 검증을 마친 후 에디터의 Save As로 `/Game/Maps/RPG_Adventure`에 저장한다. `Scripts/CreateRPGWorld.py`는 이전 프로토타입 전체를 다시 만드는 별도 스크립트이므로 이 마을을 보존하려면 실행하지 않는다.

적용 전 백업: `Saved/Backups/ElderboomVillage_20260922_101433/RPG_Adventure.umap`.
백업 SHA-256: `85B0D4747ECBB25DE89D4EDB656EE5C25D2D36F7B26E5B8EBD580C919151152D`.
복구할 때는 에디터를 닫고 백업 파일을 `Content/Maps/RPG_Adventure.umap`에 복사한다.

## 검증 도구

`Scripts/ValidateElderboomVillage.py`는 렌더링을 켠 에디터의 `-ExecutePythonScript`로 실행한다. 고유한 `-RPGTestSaveSlot=RPGTest_<이름>`이 필수다. 시작점부터 미라 앞, 출구, 첫 사냥터까지 실제 이동 입력으로 왕복한다. 텔레포트는 사용하지 않는다. 스크린샷과 `Saved/ElderboomWalkReport.json`을 출력한다. 프레임 시간은 해당 에디터 실행의 참고 수치이며 패키지 성능 보증이 아니다.

기능 회귀 검증 대상: `UnrealTPS.World.PIERegions`, `UnrealTPS.Quests.HarvestAndDelivery`, `UnrealTPS.Boss.TravelRetryRewards`, `UnrealTPS.RPG.SaveRoundTrip`, `UnrealTPS.RPG.PIEFlow`, `UnrealTPS.Skills.PIEFlow`.

적용 구조 보고서: `Saved/ElderboomApplyReport.json`.
기능 테스트 보고서: `Saved/Automation/ElderboomVerified/index.json`.
플레이 화면: `Saved/Automation/ElderboomPlayer.png`.

2026-09-22 검증 결과: 실제 이동 입력으로 9개 경유 지점 왕복 성공. 최종 재질 수정 후 렌더링에서 건물·우물·지면·광장 표시와 재질 컴파일 오류 없음 확인. 위 에디터 자동 테스트 6개 모두 성공, 실패·미실행·오류 0개. 안전구역·회복·부활, 퀘스트 수락과 완료, 필드 AI, 보스 입장·귀환, 저장 복원과 스킬 흐름을 확인했다.

테스트에는 기존 미라의 Additive Idle 단일 노드 애니메이션, 내비게이션 초기화, 엔진 렌더 스레드 경고와 의도적으로 저장 실패·손상을 유발하는 저장 테스트 경고가 남는다. 이번 작업에서 NPC 애니메이션은 변경하지 않았다. 패키지 빌드·배포 성능 검증은 수행하지 않았다.

## 마을·필드 수목 교체

2026-09-22 후속 작업: 기존 도형 나무와 마을의 초기 수목을 Elderboom Black Alder 4종으로 교체했다. 마을 16그루, 초원 31그루, 숲 34그루로 총 81그루다. 기존 뿌리 위치를 유지하면서 마을 높이 6–10m, 초원 8–14m, 숲 10–16m 범위의 균일 스케일과 0–360도 회전을 랜덤하게 적용했다. 랜덤 시드 `20260922`로 결과를 재현하며 배치를 맵에 저장한다.

잎과 가지의 복잡한 충돌은 끄고, 줄기 위치에 반경 15–30cm의 숨겨진 원통 충돌을 둔다. 내비게이션에는 줄기만 장애물로 반영한다. 나무 외 액터 331개의 클래스·위치·회전·스케일 및 정적 메시·재질 참조가 유지되는지 스크립트에서 확인했다.

재생성 스크립트: `Scripts/ReplaceElderboomTrees.py`. 실행 방식과 작업 맵은 마을 적용 스크립트와 같으며, 시작 맵은 직접 덮어쓰지 않는다. 기존 랜덤 수목이 있으면 같은 위치에 다시 생성한다. 마을 적용 스크립트도 이 수목은 유지한다.

교체 전 백업: `Saved/Backups/ElderboomTrees_20260922_104115/RPG_Adventure.umap`.
배치별 종류·높이·스케일·회전 기록: `Saved/ElderboomTreesReport.json`.

교체 후 검증: 실제 캐릭터의 마을↔첫 사냥터 왕복 성공. `UnrealTPS.World.PIERegions` 성공(실패·미실행 0)으로 지역·안전구역·다리 내비게이션·적 순찰/추격/복귀·리스폰을 확인했다. 보고서는 `Saved/Automation/ElderboomTrees/index.json`, 전체 화면은 `Saved/Automation/ElderboomTreesOverview.png`에 저장했다.

## 필드 지면 텍스처

`Scripts/ApplyElderboomFieldGround.py`는 초원·숲 바닥과 경계 언덕에 `M_EV_FieldTerrain`, 이동 경로에 `M_EV_FieldPath`를 적용한 작업 맵을 만든다. 바닥 3개(마을 연결부 포함)·언덕 44개·길 7개가 대상이다. 두 재질은 `/Game/RPG/World/Elderboom`에 저장하며 원본 에셋을 변경하지 않는다.

초원에는 `Mossy_Ground`, 숲에는 `Mossy_Forest_Floor`의 색상·노멀 텍스처를 사용한다. X=8500–11000cm 구간에서 두 질감을 섞는다. 월드 좌표 기준 4m 크기로 삼면 투사해 서로 다른 바닥과 비탈에서도 질감 크기를 유지한다. 마을 바닥도 같은 지면 재질을 사용해 초원 경계의 단색 띠를 없앤다. 광장 석재와 건물 재질은 유지한다.

길은 숲 바닥 질감을 갈색 흙으로 조정하고 노멀과 거칠기를 적용한다. 전체 691개 액터의 위치·회전·스케일·메시·충돌 설정 및 대상 이외 정적 메시 재질이 유지되는지 스크립트에서 확인했다.

변경 전 백업: `Saved/Backups/ElderboomFieldGround_20260922_105123/RPG_Adventure.umap`.
변경 보고서: `Saved/ElderboomFieldGroundReport.json`.
플레이 렌더링 화면: `Saved/Automation/FieldGroundMeadow.png`, `FieldGroundForest.png`, `FieldGroundTown.png`.

검증: 저장된 작업 맵을 새 에디터에서 열어 세 지역의 실제 PIE 화면과 재질 컴파일 오류 없음을 확인했다. 시작 맵으로 반영한 뒤 다시 로드하여 54개 대상의 재질 참조와 전체 액터 수를 확인했다. `SetMaterial`만으로는 commandlet에서 맵이 변경된 것으로 표시되지 않을 수 있어, 적용 스크립트는 작업 맵을 명시적으로 저장한다.

## 돌담 마당과 마을 장식 확장

2026-09-22: `DesignElderboomVillage.py`로 네 주택을 두 가지 샘플 조립체로 재배치하고, 각 집을 낮은 이끼 돌담과 열린 대문으로 둘렀다. 중앙 우물 광장, 벤치, 목재 출입구, 작은 꽃밭 3개와 집별 생활 소품을 추가했다. 길과 광장 표면을 낮춰 바닥에 맞췄으며 건물 내부는 열지 않았다. 생성한 정적 메시 액터는 `EV_Design_` 접두사와 `ElderboomVillage/Design` 폴더로 구분한다.

풀 3종 5,035개와 꽃 2종 261개를 Native Foliage 인스턴스로 저장한다. 풀의 크기·회전·간격은 고정 시드로 무작위 배치하며 광장, 길, 건물과 큰 소품의 바닥은 비운다. 원본 수풀 타입을 프로젝트 소유 `FT_EV_Design_*` 5개로 복제했으며 충돌과 내비게이션 기여, 그림자를 끄고 45–65m 거리 컬링을 설정했다.

에셋의 먼 거리 풀 빌보드가 밝은 십자 형태로 보여 풀 인스턴스 컴포넌트는 메시의 첫 LOD를 사용하도록 고정했다. 사용 메시 자체가 축소된 `lod1` 에셋이며 종류별 864·188·464 삼각형이다. 원본 메시와 재질은 변경하지 않는다.

집과 카메라를 덮던 추가 대형 나무 37개를 정리했다. 기존 랜덤 수목 81그루는 유지하고 마을 가장자리의 4그루만 담장 밖으로 옮겼다. 마을 바위와 서쪽 경계에는 석재 재질을 적용했다. 게임플레이 액터와 마을 동쪽 X>2250cm의 배경 346개는 클래스·변환·메시·재질이 유지되는지 비교한다.

확장 전 백업: `Saved/Backups/ElderboomVillageDesign_20260922_111032/RPG_Adventure.umap`.
백업 SHA-256: `139AEEFA61AF4C117FF0F01523B256C5C59F8445543AA215DEB433691A6DC226`.
배치 보고서: `Saved/VillageDesignReport.json`.

`Scripts/ValidateVillageDesign.py`는 작업 맵에서 미라 앞 → 네 집의 마당 입구 → 첫 사냥터 → 시작점까지 24개 경유 지점을 실제 이동 입력으로 걷는다. 실행 방법은 기존 렌더링 검증과 같으며 고유한 테스트 저장 슬롯이 필수다. 보고서는 `Saved/VillageDesignWalkReport.json`, 화면은 `Saved/Automation/VillageDesignOverview.png`, `VillageDesignPlayer.png`, `VillageDesignGarden.png`에 저장한다.

24개 경유 지점 왕복을 통과했다. 최종 렌더링에서 담장·주택·풀밭을 확인하고, 백업 이후 시작 맵이 변경되지 않았음을 SHA-256으로 검사한 뒤 `RPG_Adventure`에 반영했다. 다시 로드해 전체 액터 790개, 설계 액터 378개, 식생 인스턴스 5,296개와 기존 게임플레이 클래스 수·위치, 풀의 충돌·LOD 설정을 확인했다. 반영 보고서는 `Saved/VillageDesignPromoteReport.json`이다.

최종 시작 맵에서 `UnrealTPS.World.PIERegions`, `UnrealTPS.Quests.HarvestAndDelivery`, `UnrealTPS.Boss.TravelRetryRewards` 3개 모두 성공했다(실패·미실행 0). 퀘스트 수락·완료, 지역 이동과 필드 AI, 안전구역 회복과 리스폰, 보스 입장·재시도·보상·귀환을 확인했다. 보고서는 `Saved/Automation/VillageDesign/index.json`이다. 기존 엔진·NPC 경고는 남으며 사용자 저장 파일 대신 별도 테스트 슬롯을 사용했다.

후속 고대 유적 성당 배치는 `Docs/AncientRuinsChurch.md`와 `Scripts/DesignElderboomRuins.py`에서 관리한다. 마을 재생성 스크립트는 `EV_Ruins_` 성당 액터를 유지한다.
