enum BFL_EHintItem
{
	CHEMLIGHT,
	ROAD_FLARE,
	TRIP_FLARE
}

//! Shows a control hint while a chemlight or flare is in the hand
[BaseContainerProps()]
class BFL_ChemlightCondition : SCR_AvailableActionCondition
{
	[Attribute("0", UIWidgets.ComboBox, "Which item", "", ParamEnumArray.FromEnum(BFL_EHintItem))]
	protected BFL_EHintItem m_eItem;

	[Attribute("0", UIWidgets.CheckBox, "Cracked, lit or tied already")]
	protected bool m_bCracked;

	//------------------------------------------------------------------------------------------------
	override bool IsAvailable(notnull SCR_AvailableActionsConditionData data)
	{
		BFL_ChemlightComponent chemlight = BFL_ChemlightComponent.Cast(data.GetHeldGadgetComponent());
		return GetReturnResult(chemlight && chemlight.GetHintItem() == m_eItem && chemlight.IsSecondStep() == m_bCracked);
	}
}
