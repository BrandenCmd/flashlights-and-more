[EntityEditorProps(category: "GameScripted/Gadgets", description: "Actions along a trip wire that is set up", color: "0 0 255 255")]
class BFL_TripWireComponentClass : ScriptComponentClass
{
}

//! Stands at the far end of a trip wire and looks along it. Every machine has it, the server deletes it with the wire.
class BFL_TripWireComponent : ScriptComponent
{
	[RplProp()]
	protected float m_fLength;

	protected BFL_TripFlareComponent m_Flare; // only on the server

	//------------------------------------------------------------------------------------------------
	//! \return length of the wire [m]
	float GetLength()
	{
		return m_fLength;
	}

	//------------------------------------------------------------------------------------------------
	//! Call on the server
	void Setup(notnull BFL_TripFlareComponent flare, float length)
	{
		m_Flare = flare;
		m_fLength = length;
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	//! Call on the server: the pull on the wire is gone, which sets off the flare
	void Cut()
	{
		// Not now, it deletes the entity whose action is running
		if (m_Flare)
			GetGame().GetCallqueue().Call(m_Flare.Ignite);
	}
}

//! Cuts a trip wire. The prefab has one of these for each metre, those beyond the end of the wire stay hidden.
class BFL_CutTripWireAction : ScriptedUserAction
{
	protected static const float FLARE_GAP = 0.5; // m, leaves room for the actions of the flare
	protected static const float SPOTTING_DISTANCE = 1.2; // m from the feet or the eyes, so that it does not give away the wire

	[Attribute("0", UIWidgets.EditBox, desc: "Where it is along the wire\n[m]")]
	protected float m_fAlong;

	//------------------------------------------------------------------------------------------------
	override bool CanBeShownScript(IEntity user)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(user);
		BFL_TripWireComponent wire = BFL_TripWireComponent.Cast(GetOwner().FindComponent(BFL_TripWireComponent));
		if (!character || !wire || character.IsInVehicle())
			return false;

		if (m_fAlong > Math.Max(wire.GetLength() - FLARE_GAP, 0))
			return false;

		vector position = GetOwner().CoordToParent(vector.Forward * m_fAlong);
		return vector.Distance(position, character.EyePosition()) < SPOTTING_DISTANCE || vector.Distance(position, character.GetOrigin()) < SPOTTING_DISTANCE;
	}

	//------------------------------------------------------------------------------------------------
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		if (!Replication.IsServer())
			return;

		BFL_TripWireComponent wire = BFL_TripWireComponent.Cast(pOwnerEntity.FindComponent(BFL_TripWireComponent));
		if (wire)
			wire.Cut();
	}
}

//! Makes a trip flare safe that was not set off. Also works for somebody without room for it, then it stays where it stands.
class BFL_MakeSafeTripFlareAction : ScriptedUserAction
{
	//------------------------------------------------------------------------------------------------
	override bool CanBeShownScript(IEntity user)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(user);
		BFL_TripFlareComponent flare = BFL_TripFlareComponent.Cast(GetOwner().FindComponent(BFL_TripFlareComponent));
		return character && !character.IsInVehicle() && flare && flare.IsSet() && !flare.IsToggledOn();
	}

	//------------------------------------------------------------------------------------------------
	override void PerformAction(IEntity pOwnerEntity, IEntity pUserEntity)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(pUserEntity);
		BFL_TripFlareComponent flare = BFL_TripFlareComponent.Cast(pOwnerEntity.FindComponent(BFL_TripFlareComponent));
		if (character && flare && Replication.IsServer())
			flare.Disarm(character);
	}
}
