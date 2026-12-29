//! Switches a crewed searchlight on or off, from behind it or while standing next to it
class BFL_SearchlightAction : ScriptedUserAction
{
	protected BFL_SearchlightComponent m_Searchlight;

	//------------------------------------------------------------------------------------------------
	override void Init(IEntity pOwnerEntity, GenericComponent pManagerComponent)
	{
		m_Searchlight = BFL_SearchlightComponent.Cast(pOwnerEntity.FindComponent(BFL_SearchlightComponent));
	}

	//------------------------------------------------------------------------------------------------
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		// The user's machine runs this too, the light state comes from the server
		if (m_Searchlight && RplSession.Mode() != RplMode.Client)
			m_Searchlight.Toggle();
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBroadcastScript()
	{
		return false;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBeShownScript(IEntity user)
	{
		return m_Searchlight != null;
	}

	//------------------------------------------------------------------------------------------------
	override bool GetActionNameScript(out string outName)
	{
		UIInfo info = GetUIInfo();
		if (!info)
			return false;

		outName = info.GetName();
		if (m_Searchlight && m_Searchlight.IsLit())
			outName += " #AR-UserAction_State_Off";
		else
			outName += " #AR-UserAction_State_On";

		return true;
	}
}
