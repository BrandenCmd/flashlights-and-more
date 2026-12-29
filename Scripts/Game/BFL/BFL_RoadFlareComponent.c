[EntityEditorProps(category: "GameScripted/Gadgets", description: "Road flare that is lit once, then burns until it is used up", color: "0 0 255 255")]
class BFL_RoadFlareComponentClass : BFL_ChemlightComponentClass
{
}

//! Handheld flare. Works like a chemlight, but burns: it flickers, smokes, hisses, goes out under water and cannot be put away lit.
class BFL_RoadFlareComponent : BFL_ChemlightComponent
{
	protected static const int FLICKER_INTERVAL = 60; // ms
	protected static const int BURN_CHECK_INTERVAL = 500; // ms
	protected static const int MAX_STOWED_CHECKS = 3;
	protected static const float FRESH_TIME = 2; // s, whoever sees it later does not hear it being lit

	[Attribute("", UIWidgets.ResourceNamePicker, desc: "Model once it was lit", params: "xob", category: "Flare")]
	protected ResourceName m_sLitModel;

	[Attribute("", UIWidgets.EditBox, desc: "Replaces materials once it was lit", category: "Flare")]
	protected string m_sLitRemap;

	[Attribute("", UIWidgets.ResourceNamePicker, desc: "Flame and smoke", params: "ptc", category: "Flare")]
	protected ResourceName m_sEffect;

	[Attribute("0 0.15 0", UIWidgets.Coords, desc: "Where the flame starts, from the middle of the item\n[m]", category: "Flare")]
	protected vector m_vFlame;

	[Attribute("0.05", UIWidgets.EditBox, desc: "How far in front of that point the light shines from\n[m]", category: "Flare")]
	protected float m_fLightDistance;

	[Attribute("0.1", UIWidgets.EditBox, desc: "How much the brightness flickers", params: "0 1", category: "Flare")]
	protected float m_fFlicker;

	[Attribute("SOUND_FLARE_BURNING_LP", UIWidgets.EditBox, desc: "Sound while it burns", category: "Flare")]
	protected string m_sBurnSound;

	[Attribute("", UIWidgets.EditBox, desc: "Sound when it is lit", category: "Flare")]
	protected string m_sIgniteSound;

	protected ParticleEffectEntity m_Effect;
	protected AudioHandle m_BurnSound = AudioHandle.Invalid;
	protected bool m_bLitLook;
	protected int m_iStowedChecks;

	//------------------------------------------------------------------------------------------------
	override BFL_EHintItem GetHintItem()
	{
		return BFL_EHintItem.ROAD_FLARE;
	}

	//------------------------------------------------------------------------------------------------
	bool IsBurning()
	{
		return GetTimeLeft() > 0;
	}

	//------------------------------------------------------------------------------------------------
	//! \return false when it cannot simply be put into a pocket
	bool CanBeStowed()
	{
		return !IsBurning();
	}

	//------------------------------------------------------------------------------------------------
	//! \return false when nobody can take it any more
	bool CanBeTaken()
	{
		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! \return flame in the world
	protected vector GetFlamePosition()
	{
		return GetOwner().CoordToParent(m_vFlame);
	}

	//------------------------------------------------------------------------------------------------
	override protected vector GetLightPosition()
	{
		vector position = GetFlamePosition() + GetOwner().VectorToParent(vector.Up) * m_fLightDistance;
		if (m_iMode == EGadgetMode.ON_GROUND)
			position = position + vector.Up * m_fGroundLift;

		return position;
	}

	//------------------------------------------------------------------------------------------------
	override protected float GetFlicker()
	{
		float time = GetOwner().GetWorld().GetWorldTime() * 0.001;
		float wave = Math.Sin(time * 23) * 0.4 + Math.Sin(time * 37.7 + 1.3) * 0.35 + Math.RandomFloat(-0.25, 0.25);
		return 1 + wave * m_fFlicker;
	}

	//------------------------------------------------------------------------------------------------
	override protected int GetLookInterval()
	{
		return FLICKER_INTERVAL;
	}

	//------------------------------------------------------------------------------------------------
	override protected void PlayUseSound()
	{
	}

	//------------------------------------------------------------------------------------------------
	override protected void StartLook()
	{
		if (Replication.IsServer() && m_bCracked)
			StartBurnCheck();

		super.StartLook();
	}

	//------------------------------------------------------------------------------------------------
	override protected void UpdateLook()
	{
		super.UpdateLook();
		if (m_bCracked && !m_bLitLook)
			ShowLit();

		if (IsBurning() && m_iMode != EGadgetMode.IN_STORAGE)
			StartEffect();
		else
			StopEffect();
	}

	//------------------------------------------------------------------------------------------------
	protected ResourceName GetLitModel()
	{
		return m_sLitModel;
	}

	//------------------------------------------------------------------------------------------------
	protected void ShowLit()
	{
		m_bLitLook = true;
		Resource model = Resource.Load(GetLitModel());
		if (model && model.IsValid())
			GetOwner().SetObject(model.GetResource().ToVObject(), m_sLitRemap);

		if (GetAge() > FRESH_TIME || m_sIgniteSound.IsEmpty())
			return;

		SoundComponent sound = SoundComponent.Cast(GetOwner().FindComponent(SoundComponent));
		if (sound)
			sound.SoundEvent(m_sIgniteSound);
	}

	//------------------------------------------------------------------------------------------------
	protected void StartEffect()
	{
		if (!m_Effect && !m_sEffect.IsEmpty())
		{
			ParticleEffectEntitySpawnParams params = new ParticleEffectEntitySpawnParams();
			params.TargetWorld = GetOwner().GetWorld();
			params.Parent = GetOwner();
			params.Transform[3] = m_vFlame;
			params.UseFrameEvent = true;
			m_Effect = ParticleEffectEntity.SpawnParticleEffect(m_sEffect, params);
		}

		SoundComponent sound = SoundComponent.Cast(GetOwner().FindComponent(SoundComponent));
		if (sound && (m_BurnSound == AudioHandle.Invalid || sound.IsFinishedPlaying(m_BurnSound)))
			m_BurnSound = sound.SoundEvent(m_sBurnSound);
	}

	//------------------------------------------------------------------------------------------------
	protected void StopEffect()
	{
		if (m_Effect)
			m_Effect.StopEmission();

		m_Effect = null;
		if (m_BurnSound == AudioHandle.Invalid)
			return;

		SoundComponent sound = SoundComponent.Cast(GetOwner().FindComponent(SoundComponent));
		if (sound)
			sound.Terminate(m_BurnSound);

		m_BurnSound = AudioHandle.Invalid;
	}

	//------------------------------------------------------------------------------------------------
	//! On the server
	protected void StartBurnCheck()
	{
		GetGame().GetCallqueue().Remove(CheckBurning);
		if (IsBurning())
			GetGame().GetCallqueue().CallLater(CheckBurning, BURN_CHECK_INTERVAL, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckBurning()
	{
		if (!IsBurning())
		{
			GetGame().GetCallqueue().Remove(CheckBurning);
			OnBurntOut();
			return;
		}

		if (ChimeraWorldUtils.TryGetWaterSurfaceSimple(GetOwner().GetWorld(), GetFlamePosition()))
		{
			PutOut();
			return;
		}

		if (m_iMode != EGadgetMode.IN_STORAGE)
		{
			m_iStowedChecks = 0;
			return;
		}

		// Nobody keeps a burning flare in a pocket
		m_iStowedChecks++;
		if (m_iStowedChecks < MAX_STOWED_CHECKS)
			return;

		m_iStowedChecks = 0;
		if (!DropFromStorage())
			PutOut();
	}

	//------------------------------------------------------------------------------------------------
	protected bool DropFromStorage()
	{
		InventoryItemComponent item = InventoryItemComponent.Cast(GetOwner().FindComponent(InventoryItemComponent));
		if (!item || !item.GetParentSlot())
			return false;

		InventoryStorageManagerComponent inventory = InventoryStorageManagerComponent.Cast(GetOwner().GetRootParent().FindComponent(InventoryStorageManagerComponent));
		return inventory && inventory.TryRemoveItemFromStorage(GetOwner(), item.GetParentSlot().GetStorage());
	}

	//------------------------------------------------------------------------------------------------
	//! On the server, ends it before its time
	void PutOut()
	{
		ChimeraWorld world = ChimeraWorld.CastFrom(GetOwner().GetWorld());
		if (!world || !IsBurning())
			return;

		m_CrackedAt = world.GetServerTimestamp().PlusSeconds(-m_aFade[m_aFade.Count() - 1].m_fMinutes * 60 - 1);
		Replication.BumpMe();
		StartLook();
	}

	//------------------------------------------------------------------------------------------------
	//! On the server
	protected void OnBurntOut()
	{
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		StopEffect();
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(CheckBurning);

		super.OnDelete(owner);
	}
}
