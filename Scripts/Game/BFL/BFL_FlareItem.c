[EntityEditorProps(category: "GameScripted/Components", description: "Inventory item component of the flares")]
class BFL_FlareItemComponentClass : SCR_BaseInventoryItemComponentClass
{
}

//! Keeps burning and set flares out of the list of items around the player
class BFL_FlareItemComponent : SCR_BaseInventoryItemComponent
{
	//------------------------------------------------------------------------------------------------
	override bool ShouldHideInVicinity()
	{
		BFL_RoadFlareComponent flare = BFL_RoadFlareComponent.Cast(GetOwner().FindComponent(BFL_RoadFlareComponent));
		return flare && (!flare.CanBeStowed() || !flare.CanBeTaken());
	}
}

//! Puts a flare into a pocket, so not while it burns or is set
class BFL_FlarePickUpAction : SCR_PickUpItemAction
{
	//------------------------------------------------------------------------------------------------
	override bool CanBeShownScript(IEntity user)
	{
		BFL_RoadFlareComponent flare = BFL_RoadFlareComponent.Cast(GetOwner().FindComponent(BFL_RoadFlareComponent));
		return flare && flare.CanBeStowed() && flare.CanBeTaken() && super.CanBeShownScript(user);
	}
}

//! Takes a flare into the hand, also a burning road flare
class BFL_FlareEquipAction : SCR_EquipItemAction
{
	//------------------------------------------------------------------------------------------------
	override bool CanBeShownScript(IEntity user)
	{
		BFL_RoadFlareComponent flare = BFL_RoadFlareComponent.Cast(GetOwner().FindComponent(BFL_RoadFlareComponent));
		return flare && flare.CanBeTaken() && super.CanBeShownScript(user);
	}
}

//! Takes down a trip flare that was not set off
class BFL_DisarmTripFlareAction : SCR_PickUpItemAction
{
	//------------------------------------------------------------------------------------------------
	override bool CanBeShownScript(IEntity user)
	{
		BFL_TripFlareComponent flare = BFL_TripFlareComponent.Cast(GetOwner().FindComponent(BFL_TripFlareComponent));
		return flare && flare.IsSet() && !flare.IsToggledOn() && super.CanBeShownScript(user);
	}
}

[EntityEditorProps(category: "GameScripted/Components", description: "Sets off a trip flare that is shot")]
class BFL_FlareDamageManagerClass : SCR_DamageManagerComponentClass
{
}

class BFL_FlareDamageManager : SCR_DamageManagerComponent
{
	//------------------------------------------------------------------------------------------------
	override event protected void OnDamageStateChanged(EDamageState newState, EDamageState previousDamageState, bool isJIP)
	{
		if (newState != EDamageState.DESTROYED || !Replication.IsServer())
			return;

		BFL_TripFlareComponent flare = BFL_TripFlareComponent.Cast(GetOwner().FindComponent(BFL_TripFlareComponent));
		if (flare)
			flare.Ignite();
	}
}
