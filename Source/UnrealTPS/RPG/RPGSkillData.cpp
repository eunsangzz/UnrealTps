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
}

const FRPGSkillDefinition* URPGSkillData::Find(ERPGSkill Skill) const
{
	switch (Skill)
	{
	case ERPGSkill::IceDash: return &IceDash;
	case ERPGSkill::FrostNova: return &FrostNova;
	case ERPGSkill::IceBarrier: return &IceBarrier;
	case ERPGSkill::EternalWinter: return &EternalWinter;
	default: return nullptr;
	}
}
