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
}

const FRPGSkillDefinition* URPGSkillData::Find(ERPGSkill Skill) const
{
	switch (Skill)
	{
	case ERPGSkill::IceDash: return &IceDash;
	case ERPGSkill::FrostNova: return &FrostNova;
	default: return nullptr;
	}
}
