// Copyright Frontier1755. All Rights Reserved.

#include "Core/FrontierGameplayTags.h"

namespace FrontierGameplayTags
{
	// Input Tags
	UE_DEFINE_GAMEPLAY_TAG(Input_Action_Primary, "Input.Action.Primary");
	UE_DEFINE_GAMEPLAY_TAG(Input_Action_Heavy, "Input.Action.Heavy");
	UE_DEFINE_GAMEPLAY_TAG(Input_Action_ParryBlock, "Input.Action.ParryBlock");
	UE_DEFINE_GAMEPLAY_TAG(Input_Action_Dodge, "Input.Action.Dodge");
	UE_DEFINE_GAMEPLAY_TAG(Input_Action_Reload, "Input.Action.Reload");
	UE_DEFINE_GAMEPLAY_TAG(Input_Action_JumpVault, "Input.Action.JumpVault");
	UE_DEFINE_GAMEPLAY_TAG(Input_Action_QuickSwap, "Input.Action.QuickSwap");

	// Movement State Tags
	UE_DEFINE_GAMEPLAY_TAG(State_Movement_Sprinting, "State.Movement.Sprinting");
	UE_DEFINE_GAMEPLAY_TAG(State_Movement_Crouching, "State.Movement.Crouching");
	UE_DEFINE_GAMEPLAY_TAG(State_Movement_Vaulting, "State.Movement.Vaulting");
	UE_DEFINE_GAMEPLAY_TAG(State_Movement_Dodging, "State.Movement.Dodging");

	// Combat State Tags
	UE_DEFINE_GAMEPLAY_TAG(State_Combat_Aiming, "State.Combat.Aiming");
	UE_DEFINE_GAMEPLAY_TAG(State_Combat_Attacking, "State.Combat.Attacking");
	UE_DEFINE_GAMEPLAY_TAG(State_Combat_ComboWindow, "State.Combat.ComboWindow");
	UE_DEFINE_GAMEPLAY_TAG(State_Combat_Recovery, "State.Combat.Recovery");
	UE_DEFINE_GAMEPLAY_TAG(State_Combat_ParryWindow, "State.Combat.ParryWindow");
	UE_DEFINE_GAMEPLAY_TAG(State_Combat_Blocking, "State.Combat.Blocking");
	UE_DEFINE_GAMEPLAY_TAG(State_Combat_Reloading, "State.Combat.Reloading");
	UE_DEFINE_GAMEPLAY_TAG(State_Combat_PostureBroken, "State.Combat.PostureBroken");
	UE_DEFINE_GAMEPLAY_TAG(State_Combat_Dead, "State.Combat.Dead");

	// Weapon State Tags
	UE_DEFINE_GAMEPLAY_TAG(State_Weapon_Sheathed, "State.Weapon.Sheathed");
	UE_DEFINE_GAMEPLAY_TAG(State_Weapon_Drawn, "State.Weapon.Drawn");

	// Environment, Status & Cooldown Tags
	UE_DEFINE_GAMEPLAY_TAG(Status_Weather_Rain, "Status.Weather.Rain");
	UE_DEFINE_GAMEPLAY_TAG(Status_Powder_Damp, "Status.Powder.Damp");
	UE_DEFINE_GAMEPLAY_TAG(Status_ObscuredBySmoke, "Status.ObscuredBySmoke");
	UE_DEFINE_GAMEPLAY_TAG(Status_Stamina_RegenPaused, "Status.Stamina.RegenPaused");
	UE_DEFINE_GAMEPLAY_TAG(Cooldown_Dodge, "Cooldown.Dodge");
	UE_DEFINE_GAMEPLAY_TAG(Cooldown_SmokeFlash, "Cooldown.SmokeFlash");
	UE_DEFINE_GAMEPLAY_TAG(Cooldown_WarCry, "Cooldown.WarCry");
	UE_DEFINE_GAMEPLAY_TAG(Cooldown_SecondWind, "Cooldown.SecondWind");

	// Technique Tags
	UE_DEFINE_GAMEPLAY_TAG(Tech_IaijutsuDraw, "Tech.IaijutsuDraw");
	UE_DEFINE_GAMEPLAY_TAG(Tech_BayonetHook, "Tech.BayonetHook");
	UE_DEFINE_GAMEPLAY_TAG(Tech_RunningLoad, "Tech.RunningLoad");
	UE_DEFINE_GAMEPLAY_TAG(Tech_OffHandPistolShot, "Tech.OffHandPistolShot");

	// SetByCaller Data Tags
	UE_DEFINE_GAMEPLAY_TAG(Data_Magnitude, "Data.Magnitude");
}
