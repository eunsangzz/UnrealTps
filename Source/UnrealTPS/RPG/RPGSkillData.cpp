#include "RPGSkillData.h"

URPGSkillData::URPGSkillData()
{
	IceDash.Name = NSLOCTEXT("RPGSkills", "IceDash", "빙결 돌진");
	IceDash.Description = NSLOCTEXT("RPGSkills", "IceDashDescription", "전방으로 돌진하며 적을 베고 2초 동안 30% 둔화시킵니다. 장애물에 닿으면 멈춥니다.");
	FrostNova.Name = NSLOCTEXT("RPGSkills", "FrostNova", "서리 폭발");
	FrostNova.Description = NSLOCTEXT("RPGSkills", "FrostNovaDescription", "주변 3m에 서리를 폭발시켜 피해를 주고 적의 이동과 공격을 1초 동안 동결합니다.");
	FrostNova.DamageMultiplier = 2.f;
	FrostNova.DamagePerRank = 0.5f;
	FrostNova.Cooldown = 12.f;
	FrostNova.CooldownReductionPerRank = 1.f;
	FrostNova.Range = 300.f;
	FrostNova.CastDuration = 0.45f;

	IceBarrier.Name = NSLOCTEXT("RPGSkills", "Barrier", "얼음 장벽");
	IceBarrier.Description = NSLOCTEXT("RPGSkills", "BarrierDescription", "6초간 피해를 흡수하고 시전 시 주변 4m의 적을 2초간 30% 둔화합니다.");
	IceBarrier.Range = 400.f;
	IceBarrier.CastDuration = .4f;
	IceBarrier.DamageMultiplier = IceBarrier.DamagePerRank = 0.f;
	IceBarrier.Cooldown = 18.f;
	IceBarrier.CooldownReductionPerRank = 1.5f;

	EternalWinter.Name = NSLOCTEXT("RPGSkills", "Winter", "영원한 겨울");
	EternalWinter.Description = NSLOCTEXT("RPGSkills", "WinterDescription", "시전 지점 6m 안에 3초간 눈보라를 일으킵니다. 5회 공격하며 마지막에 적을 동결합니다.");
	EternalWinter.Range = 600.f;
	EternalWinter.CastDuration = .85f;
	EternalWinter.DamageMultiplier = .85f;
	EternalWinter.DamagePerRank = .2f;
	EternalWinter.Cooldown = 32.f;
	EternalWinter.CooldownReductionPerRank = 3.f;

	auto BowSkill = [](FRPGSkillDefinition& Def, FText Name, FText Description, float Power,
		float PerRank, float Cooldown, float Reduction, float Range, float Cast)
	{
		Def.Name = Name;
		Def.Description = Description;
		Def.DamageMultiplier = Power;
		Def.DamagePerRank = PerRank;
		Def.Cooldown = Cooldown;
		Def.CooldownReductionPerRank = Reduction;
		Def.Range = Range;
		Def.CastDuration = Cast;
	};
	BowSkill(MultiShot, NSLOCTEXT("RPGSkills","MultiShot","다중 사격"),
		NSLOCTEXT("RPGSkills","MultiShotDesc","부채꼴로 화살 5발을 쏩니다. 가까운 적은 여러 발에 맞을 수 있습니다."),
		1.05f, .2f, 6.f, .5f, 2400.f, .46f);
	BowSkill(PiercingShot, NSLOCTEXT("RPGSkills","PiercingShot","관통 사격"),
		NSLOCTEXT("RPGSkills","PiercingShotDesc","직선으로 36m까지 날아가 경로의 적을 관통합니다. 벽에 닿으면 멈춥니다."),
		2.6f, .5f, 9.f, 1.f, 3600.f, .62f);
	BowSkill(ExplosiveArrow, NSLOCTEXT("RPGSkills","ExplosiveArrow","폭발 화살"),
		NSLOCTEXT("RPGSkills","ExplosiveArrowDesc","처음 부딪힌 지점이나 최대 사거리에서 폭발해 반경 3.2m 안의 적에게 피해를 줍니다."),
		3.f, .65f, 14.f, 1.5f, 3000.f, .55f);
	BowSkill(ArrowRain, NSLOCTEXT("RPGSkills","ArrowRain","화살비"),
		NSLOCTEXT("RPGSkills","ArrowRainDesc","조준 지점 반경 4.8m에 0.6초 간격으로 5회 화살을 퍼붓습니다. 최대 거리 28m."),
		1.1f, .25f, 26.f, 2.f, 2800.f, .85f);
}

const FRPGSkillDefinition* URPGSkillData::Find(ERPGSkill Skill) const
{
	switch (Skill)
	{
	case ERPGSkill::IceDash: return &IceDash;
	case ERPGSkill::FrostNova: return &FrostNova;
	case ERPGSkill::IceBarrier: return &IceBarrier;
	case ERPGSkill::EternalWinter: return &EternalWinter;
	case ERPGSkill::MultiShot: return &MultiShot;
	case ERPGSkill::PiercingShot: return &PiercingShot;
	case ERPGSkill::ExplosiveArrow: return &ExplosiveArrow;
	case ERPGSkill::ArrowRain: return &ArrowRain;
	default: return nullptr;
	}
}
