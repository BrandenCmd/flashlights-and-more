//! Control hints: show the state of the flashlight that is braced under the pistol, not of one clipped to the gear
modded class SCR_AvailableActionsConditionData
{
	//------------------------------------------------------------------------------------------------
	override IEntity GetGadget(EGadgetType type)
	{
		if (m_GadgetManager && type == EGadgetType.FLASHLIGHT)
		{
			BFL_HandheldFlashlightComponent braced = m_GadgetManager.BFL_GetBracedFlashlight();
			if (braced)
				return braced.GetOwner();
		}

		return super.GetGadget(type);
	}
}
