//! Routes the regular gadget controls to the handheld flashlight while it is braced under a pistol
modded class SCR_GadgetManagerComponent
{
	[RplProp(onRplName: "BFL_OnBracedDisplayReplicated")]
	protected ResourceName m_sBFL_BracedDisplay; // empty while nothing is braced

	[RplProp(onRplName: "BFL_OnBracedDisplayReplicated")]
	protected bool m_bBFL_BracedLit;

	protected BFL_HandheldFlashlightComponent m_BFL_Display;
	protected ResourceName m_sBFL_ShownDisplay;

	//------------------------------------------------------------------------------------------------
	//! Call on the server
	void BFL_SetBracedDisplay(ResourceName display, bool lit)
	{
		if (m_sBFL_BracedDisplay == display && m_bBFL_BracedLit == lit)
			return;

		m_sBFL_BracedDisplay = display;
		m_bBFL_BracedLit = lit;
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	protected void BFL_OnBracedDisplayReplicated()
	{
		// May arrive before the player got this character, or while the character is still being put together
		GetGame().GetCallqueue().Remove(BFL_UpdateBracedDisplay);
		GetGame().GetCallqueue().Call(BFL_UpdateBracedDisplay);
	}

	//------------------------------------------------------------------------------------------------
	//! Shows the braced flashlight of another player, on the machines that do not know the real one
	protected void BFL_UpdateBracedDisplay()
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(GetOwner());
		if (!character)
			return;

		if (m_sBFL_BracedDisplay.IsEmpty() || character == SCR_PlayerController.GetLocalControlledEntity())
		{
			if (m_BFL_Display)
				m_BFL_Display.StopDisplay();

			m_BFL_Display = null;
			return;
		}

		// Changed straight from one kind of flashlight to another
		if (m_BFL_Display && m_sBFL_ShownDisplay != m_sBFL_BracedDisplay)
		{
			m_BFL_Display.StopDisplay();
			m_BFL_Display = null;
		}

		if (!m_BFL_Display)
		{
			EntitySpawnParams params = new EntitySpawnParams();
			params.TransformMode = ETransformMode.WORLD;
			character.GetWorldTransform(params.Transform);
			IEntity display = GetGame().SpawnEntityPrefabLocal(Resource.Load(m_sBFL_BracedDisplay), character.GetWorld(), params);
			if (!display)
				return;

			m_BFL_Display = BFL_GetFlashlight(display);
			if (!m_BFL_Display)
			{
				SCR_EntityHelper.DeleteEntityAndChildren(display);
				return;
			}

			m_sBFL_ShownDisplay = m_sBFL_BracedDisplay;
			character.AddChild(display, -1);
			m_BFL_Display.StartDisplay(character);
		}

		if (m_BFL_Display.IsToggledOn() != m_bBFL_BracedLit)
			m_BFL_Display.OnToggleActive(m_bBFL_BracedLit);
	}

	//------------------------------------------------------------------------------------------------
	protected static BFL_HandheldFlashlightComponent BFL_GetFlashlight(IEntity gadget)
	{
		if (!gadget)
			return null;

		return BFL_HandheldFlashlightComponent.Cast(gadget.FindComponent(BFL_HandheldFlashlightComponent));
	}

	//------------------------------------------------------------------------------------------------
	//! \return handheld flashlight that is braced under a pistol, if any
	BFL_HandheldFlashlightComponent BFL_GetBracedFlashlight()
	{
		array<SCR_GadgetComponent> gadgets = GetGadgetsByType(EGadgetType.FLASHLIGHT);
		if (!gadgets)
			return null;

		foreach (SCR_GadgetComponent gadget : gadgets)
		{
			BFL_HandheldFlashlightComponent flashlight = BFL_HandheldFlashlightComponent.Cast(gadget);
			if (flashlight && flashlight.IsBraced())
				return flashlight;
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	override void SetGadgetMode(IEntity gadget, EGadgetMode targetMode, bool doFocus = false)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(GetOwner());
		if (!character || character != SCR_PlayerController.GetLocalControlledEntity())
		{
			super.SetGadgetMode(gadget, targetMode, doFocus);
			return;
		}

		BFL_HandheldFlashlightComponent flashlight = BFL_GetFlashlight(gadget);
		if (targetMode == EGadgetMode.IN_HAND)
		{
			// The left hand can hold only one thing
			BFL_HandheldFlashlightComponent braced = BFL_GetBracedFlashlight();
			if (braced && braced != flashlight)
				braced.RequestBraced(false, character);

			if (flashlight && !m_HeldGadget && BFL_HandheldFlashlightComponent.CanBrace(character))
			{
				flashlight.RequestBraced(true, character);
				return;
			}
		}
		else if (flashlight && flashlight.IsBraced())
		{
			flashlight.RequestBraced(false, character);
			return;
		}

		super.SetGadgetMode(gadget, targetMode, doFocus);
	}

	//------------------------------------------------------------------------------------------------
	//! Whoever stands behind a searchlight switches that one with the flashlight key
	//! \return true when a searchlight took the key press
	protected bool BFL_ToggleOperatedSearchlight()
	{
		if (!BFL_SearchlightComponent.GetOperatedBy(GetOwner()))
			return false;

		Rpc(RPC_BFL_AskToggleSearchlight);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RPC_BFL_AskToggleSearchlight()
	{
		BFL_SearchlightComponent searchlight = BFL_SearchlightComponent.GetOperatedBy(GetOwner());
		if (searchlight)
			searchlight.Toggle();
	}

	//------------------------------------------------------------------------------------------------
	//! \return handheld flashlight the flashlight key should act on: the one that is out, otherwise any that is carried
	protected IEntity BFL_FindForInput()
	{
		if (BFL_GetFlashlight(m_HeldGadget))
			return m_HeldGadget;

		BFL_HandheldFlashlightComponent braced = BFL_GetBracedFlashlight();
		if (braced)
			return braced.GetOwner();

		array<SCR_GadgetComponent> gadgets = GetGadgetsByType(EGadgetType.FLASHLIGHT);
		if (!gadgets)
			return null;

		foreach (SCR_GadgetComponent gadget : gadgets)
		{
			if (BFL_HandheldFlashlightComponent.Cast(gadget))
				return gadget.GetOwner();
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnGadgetInput(float value, EActionTrigger reason)
	{
		// The handheld flashlight goes before a stock one that is clipped to the gear
		if (GetGadgetInputAction() == EGadgetType.FLASHLIGHT)
		{
			if (BFL_ToggleOperatedSearchlight())
				return;

			IEntity flashlight = BFL_FindForInput();
			if (flashlight)
			{
				HandleInput(flashlight, value);
				return;
			}
		}

		super.OnGadgetInput(value, reason);
	}

	//------------------------------------------------------------------------------------------------
	override void HandleInput(IEntity gadget, float inputVal)
	{
		BFL_HandheldFlashlightComponent braced = BFL_GetBracedFlashlight();
		if (braced && inputVal == 1 && BFL_IsFlashlight(gadget))
		{
			SetGadgetMode(braced.GetOwner(), EGadgetMode.IN_STORAGE);
			return;
		}

		super.HandleInput(gadget, inputVal);
	}

	//------------------------------------------------------------------------------------------------
	protected bool BFL_IsFlashlight(IEntity gadget)
	{
		return gadget && gadget.FindComponent(SCR_FlashlightComponent);
	}

	//------------------------------------------------------------------------------------------------
	override protected void ActionFlashlightToggle(float value, EActionTrigger reason)
	{
		if (BFL_ToggleOperatedSearchlight())
			return;

		// A flashlight that is out goes before one that is clipped to the gear
		BFL_HandheldFlashlightComponent flashlight = BFL_GetBracedFlashlight();
		if (!flashlight)
			flashlight = BFL_HandheldFlashlightComponent.Cast(m_HeldGadgetComponent);

		if (flashlight)
			flashlight.ActivateAction();
		else
			super.ActionFlashlightToggle(value, reason);
	}

	//------------------------------------------------------------------------------------------------
	void BFL_AskSetBraced(notnull BFL_HandheldFlashlightComponent flashlight, bool state)
	{
		RplId id = Replication.FindItemId(flashlight);
		if (id.IsValid())
			Rpc(RPC_BFL_AskSetBraced, id, state);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RPC_BFL_AskSetBraced(RplId id, bool state)
	{
		BFL_HandheldFlashlightComponent flashlight = BFL_HandheldFlashlightComponent.Cast(Replication.FindItem(id));
		if (!flashlight || !BFL_IsCarried(flashlight.GetOwner()))
			return;

		flashlight.SetBracedServer(state);
	}

	//------------------------------------------------------------------------------------------------
	//! \return true when the item is somewhere on this character
	protected bool BFL_IsCarried(IEntity item)
	{
		while (item)
		{
			if (item == GetOwner())
				return true;

			item = item.GetParent();
		}

		return false;
	}

	//------------------------------------------------------------------------------------------------
	void BFL_AskSwingChemlight(notnull BFL_ChemlightComponent chemlight)
	{
		RplId id = Replication.FindItemId(chemlight);
		if (id.IsValid())
			Rpc(RPC_BFL_AskSwingChemlight, id);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RPC_BFL_AskSwingChemlight(RplId id)
	{
		BFL_ChemlightComponent chemlight = BFL_ChemlightComponent.Cast(Replication.FindItem(id));
		if (!chemlight || !BFL_IsCarried(chemlight.GetOwner()))
			return;

		RPC_BFL_DoSwingChemlight(id);
		Rpc(RPC_BFL_DoSwingChemlight, id);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast, RplCondition.NoOwner)]
	protected void RPC_BFL_DoSwingChemlight(RplId id)
	{
		BFL_ChemlightComponent chemlight = BFL_ChemlightComponent.Cast(Replication.FindItem(id));
		if (chemlight && GetOwner() != SCR_PlayerController.GetLocalControlledEntity())
			chemlight.StartSwing();
	}

	//------------------------------------------------------------------------------------------------
	void BFL_AskThrowChemlight(notnull BFL_ChemlightComponent chemlight, vector direction)
	{
		RplId id = Replication.FindItemId(chemlight);
		if (id.IsValid())
			Rpc(RPC_BFL_AskThrowChemlight, id, direction);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RPC_BFL_AskThrowChemlight(RplId id, vector direction)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(GetOwner());
		BFL_ChemlightComponent chemlight = BFL_ChemlightComponent.Cast(Replication.FindItem(id));
		if (character && chemlight && BFL_IsCarried(chemlight.GetOwner()))
			chemlight.Throw(character, direction);
	}

	//------------------------------------------------------------------------------------------------
	//! \param[in] spot where the wire or the flare goes
	//! \param[in] normal of the surface there
	void BFL_AskPlaceTripFlare(notnull BFL_TripFlareComponent flare, vector spot, vector normal)
	{
		RplId id = Replication.FindItemId(flare);
		if (id.IsValid())
			Rpc(RPC_BFL_AskPlaceTripFlare, id, spot, normal);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Server)]
	protected void RPC_BFL_AskPlaceTripFlare(RplId id, vector spot, vector normal)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(GetOwner());
		BFL_TripFlareComponent flare = BFL_TripFlareComponent.Cast(Replication.FindItem(id));
		if (character && flare && BFL_IsCarried(flare.GetOwner()))
			flare.Place(character, spot, normal);
	}
}
