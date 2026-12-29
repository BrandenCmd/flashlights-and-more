//! Shows a control hint while a chemlight is in the hand
[BaseContainerProps()]
class BFL_ChemlightCondition : SCR_AvailableActionCondition
{
	[Attribute("0", UIWidgets.CheckBox, "Cracked already")]
	protected bool m_bCracked;

	//------------------------------------------------------------------------------------------------
	override bool IsAvailable(notnull SCR_AvailableActionsConditionData data)
	{
		BFL_ChemlightComponent chemlight = BFL_ChemlightComponent.Cast(data.GetHeldGadgetComponent());
		return GetReturnResult(chemlight && chemlight.IsToggledOn() == m_bCracked);
	}
}
