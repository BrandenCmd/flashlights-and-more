[EntityEditorProps(category: "GameScripted/Gadgets", description: "Trip flare that is set up with a wire and burns when something walks into it", color: "0 0 255 255")]
class BFL_TripFlareComponentClass : BFL_RoadFlareComponentClass
{
}

enum BFL_ETripStage
{
	CARRIED,
	WIRE_TIED, // still in the hand, the far end of the wire is fixed
	SET,
	DISARMED // still stands there, but the wire is gone
}

//! Surface trip flare. The gadget key ties the far end of the wire, the same key then sets up the flare itself.
//! Two points and their surfaces are replicated, every machine builds peg, wire and flare from those.
class BFL_TripFlareComponent : BFL_RoadFlareComponent
{
	protected static const float REACH = 2.4; // m from the eyes
	protected static const float SERVER_REACH = 4.5; // m from the feet, leaves room for lag
	protected static const float GROUND_SEARCH = 2.5; // m down, when nothing is in reach ahead
	protected static const float MIN_GROUND = 0.7; // up part of a normal
	protected static const float MAX_WALL = 0.35;
	protected static const float MIN_WIRE = 0.7; // m
	protected static const float MAX_WIRE = 15; // m
	protected static const float GIVE_UP_DISTANCE = 22; // m, the peg comes loose
	protected static const float PEG_HEIGHT = 0.4045; // m, ring above the ground
	protected static const float PEG_DEPTH = 0.37; // m of it inside a wall
	protected static const float GRIP_HEIGHT = 0.3; // m, origin above the ground
	protected static const float WALL_GAP = 0.0063; // m, origin in front of a wall
	protected static const vector HOOK = "0 0.127 0.075"; // where the wire is tied to the flare
	protected static const int WIRE_INTERVAL = 100; // ms
	protected static const float ARM_TIME = 3; // s
	protected static const float BODY_RADIUS = 0.28; // m
	protected static const float FOOT_HEIGHT = 0.05; // m
	protected static const float HEAD_ABOVE_EYES = 0.1; // m
	protected static const float CRAWL_HEIGHT = 0.35; // m, low enough to pass below the wire
	protected static const float QUERY_MARGIN = 8; // m, half a long vehicle
	protected static const float MAX_LIGHT_REACH = 450; // m, lights whose far side is beyond this are not drawn
	protected static const float MIN_LIGHT_RADIUS = 30; // m
	protected static const float BURN_DISTANCE = 0.45; // m from the flame to the middle of a body
	protected static const int BURNT_PARTS = 2; // hit zones next to the flame

	protected static const ResourceName PEG_MODEL = "{B87EF7F772C0255C}Assets/Items/Equipment/Flares/BFL_TripPeg.xob";
	protected static const ResourceName WIRE_LONG_MODEL = "{F863E961E26F8B73}Assets/Items/Equipment/Flares/BFL_TripWire_5m.xob";
	protected static const ResourceName WIRE_SHORT_MODEL = "{F8A7EAE8690FD234}Assets/Items/Equipment/Flares/BFL_TripWire_1m.xob";
	protected static const ResourceName FLARE_MODEL = "{4AF4E3D1A02F519D}Assets/Items/Equipment/Flares/BFL_TripFlare.xob";
	protected static const ResourceName WALL_MODEL = "{D2268A76AA4A3BD3}Assets/Items/Equipment/Flares/BFL_TripFlare_Wall.xob";
	protected static const string GHOST = "$remap 'BFL_Flares_A390A57E470DD3E4' '{58F07022C12D0CF5}Assets/Editor/PlacingPreview/Preview.emat';";
	protected static const string GHOST_BLOCKED = "$remap 'BFL_Flares_A390A57E470DD3E4' '{00B708D82DF9FD87}Assets/Editor/PlacingPreview/PreviewWarning.emat';";

	[Attribute("300", UIWidgets.EditBox, desc: "How far it lights up the surroundings\n[m]", category: "Flare")]
	protected float m_fRadius;

	[Attribute("0", UIWidgets.EditBox, desc: "Damage to each body part next to the flame, twice a second", category: "Flare")]
	protected float m_fBurnDamage;

	[Attribute("", UIWidgets.ResourceNamePicker, desc: "Extra sparks of the first seconds", params: "ptc", category: "Flare")]
	protected ResourceName m_sStartEffect;

	[Attribute("", UIWidgets.ResourceNamePicker, desc: "What is left once it has burned", params: "xob", category: "Flare")]
	protected ResourceName m_sBurntModel;

	[Attribute("", UIWidgets.ResourceNamePicker, desc: "What is left on a wall once it has burned", params: "xob", category: "Flare")]
	protected ResourceName m_sBurntWallModel;

	[Attribute("", UIWidgets.ResourceNamePicker, desc: "Lets people cut the wire, which sets it off. Without it the wire cannot be cut.", params: "et", category: "Flare")]
	protected ResourceName m_sWirePrefab;

	[RplProp(onRplName: "OnTripReplicated")]
	protected BFL_ETripStage m_eStage;

	[RplProp(onRplName: "OnTripReplicated")]
	protected vector m_vPeg;

	[RplProp(onRplName: "OnTripReplicated")]
	protected vector m_vPegNormal;

	[RplProp(onRplName: "OnTripReplicated")]
	protected vector m_vSpot;

	[RplProp(onRplName: "OnTripReplicated")]
	protected vector m_vSpotNormal;

	// What this machine shows
	protected IEntity m_Peg;
	protected ref array<IEntity> m_aWire = {};
	protected IEntity m_Ghost;
	protected string m_sGhostLook;
	protected bool m_bWallModel;
	protected float m_fShownRadius;
	protected bool m_bBurntLook;

	// Where the key was pressed
	protected vector m_vAskSpot;
	protected vector m_vAskNormal;

	// Server
	protected float m_fArmed; // s since it was set
	protected ref set<IEntity> m_Ignored; // touched the wire while it was armed
	protected ref map<IEntity, vector> m_mBefore = new map<IEntity, vector>(); // where everybody was at the last check
	protected ref map<IEntity, vector> m_mNow = new map<IEntity, vector>();
	protected ref array<IEntity> m_aNear = {};
	protected IEntity m_WireActions;

	//------------------------------------------------------------------------------------------------
	override BFL_EHintItem GetHintItem()
	{
		return BFL_EHintItem.TRIP_FLARE;
	}

	//------------------------------------------------------------------------------------------------
	override bool IsSecondStep()
	{
		return m_eStage != BFL_ETripStage.CARRIED;
	}

	//------------------------------------------------------------------------------------------------
	bool IsSet()
	{
		return m_eStage == BFL_ETripStage.SET;
	}

	//------------------------------------------------------------------------------------------------
	//! \return true while it stands where somebody set it up, armed or not
	bool IsPlaced()
	{
		return m_eStage == BFL_ETripStage.SET || m_eStage == BFL_ETripStage.DISARMED;
	}

	//------------------------------------------------------------------------------------------------
	override bool CanBeTaken()
	{
		return !IsSet() && !m_bCracked;
	}

	//------------------------------------------------------------------------------------------------
	//! \return true for a surface that something is hung on instead of stood on
	protected static bool IsWall(vector normal)
	{
		return Math.AbsFloat(normal[1]) < MAX_WALL;
	}

	//------------------------------------------------------------------------------------------------
	//! \return model before it goes off
	protected ResourceName GetSetModel(bool wall)
	{
		if (wall)
			return WALL_MODEL;

		return FLARE_MODEL;
	}

	//------------------------------------------------------------------------------------------------
	//! \return where the wire is tied to it
	protected vector GetHook()
	{
		return HOOK;
	}

	//------------------------------------------------------------------------------------------------
	//! \return how far its origin is above the ground
	protected float GetGripHeight()
	{
		return GRIP_HEIGHT;
	}

	//------------------------------------------------------------------------------------------------
	//! \return how far its origin is in front of a wall
	protected float GetWallGap()
	{
		return WALL_GAP;
	}

	//------------------------------------------------------------------------------------------------
	//! \return height of the wire that somebody lying down stays below
	protected float GetCrawlHeight()
	{
		return CRAWL_HEIGHT;
	}

	//------------------------------------------------------------------------------------------------
	//! \return where the wire is tied at the far end
	protected static vector GetPegEnd(vector peg, vector normal)
	{
		if (IsWall(normal))
			return peg + normal * (PEG_HEIGHT - PEG_DEPTH);

		return peg + vector.Up * PEG_HEIGHT;
	}

	//------------------------------------------------------------------------------------------------
	protected static void GetPegTransform(vector peg, vector normal, out vector transform[4])
	{
		if (IsWall(normal))
			BFL_ArmPose.MatrixFromYX(normal, vector.Up, peg - normal * PEG_DEPTH, transform);
		else
			BFL_ArmPose.MatrixFromYX(vector.Up, vector.Right, peg, transform);
	}

	//------------------------------------------------------------------------------------------------
	//! The flare stands upright and turns its trigger towards the wire, on a wall it looks away from that
	protected void GetFlareTransform(vector spot, vector normal, vector pegEnd, out vector transform[4])
	{
		vector forward = pegEnd - spot;
		vector position = spot + vector.Up * GetGripHeight();
		if (IsWall(normal))
		{
			forward = normal;
			position = spot + normal * GetWallGap();
		}

		forward[1] = 0;
		if (forward.LengthSq() < 0.0001)
			forward = vector.Forward;

		forward.Normalize();
		transform[0] = Vector(forward[2], 0, -forward[0]);
		transform[1] = vector.Up;
		transform[2] = forward;
		transform[3] = position;
	}

	//------------------------------------------------------------------------------------------------
	//! \param[out] spot
	//! \param[out] normal
	//! \return false when there is nothing to fix it to
	protected bool FindSpot(notnull ChimeraCharacter character, vector direction, out vector spot, out vector normal)
	{
		vector eyes = character.EyePosition();
		if (TraceSurface(character, eyes, eyes + direction * REACH, spot, normal))
			return true;

		// Aimed at the horizon: the ground in front of the feet
		direction[1] = 0;
		if (direction.LengthSq() < 0.01)
			return false;

		direction.Normalize();
		vector ahead = eyes + direction * 1.1;
		return TraceSurface(character, ahead, ahead - vector.Up * GROUND_SEARCH, spot, normal) && !IsWall(normal);
	}

	//------------------------------------------------------------------------------------------------
	protected bool TraceSurface(notnull ChimeraCharacter character, vector from, vector to, out vector spot, out vector normal)
	{
		array<IEntity> exclude = {character, GetOwner()};
		TraceParam trace = new TraceParam();
		trace.Start = from;
		trace.End = to;
		trace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		trace.ExcludeArray = exclude;
		float free = GetOwner().GetWorld().TraceMove(trace, null);
		if (free >= 1)
			return false;

		spot = vector.Lerp(from, to, free);
		normal = trace.TraceNorm;
		if (normal[1] < MIN_GROUND && !IsWall(normal))
			return false;

		// Only what stays where it is
		if (!trace.TraceEnt)
			return true;

		IEntity root = trace.TraceEnt.GetRootParent();
		if (ChimeraCharacter.Cast(root) || Vehicle.Cast(root) || root.FindComponent(InventoryItemComponent))
			return false;

		Physics body = root.GetPhysics();
		return !body || !body.IsDynamic();
	}

	//------------------------------------------------------------------------------------------------
	//! \return what is wrong with a wire between the peg and this spot, empty when nothing is
	protected string CheckSpot(IEntity character, vector spot, vector normal)
	{
		vector transform[4];
		vector from = GetPegEnd(m_vPeg, m_vPegNormal);
		GetFlareTransform(spot, normal, from, transform);
		vector to = GetHook().Multiply4(transform);
		float length = vector.Distance(from, to);
		if (length > MAX_WIRE)
			return "The wire is only 15 m long";

		if (length < MIN_WIRE)
			return "Too close to the other end of the wire";

		array<IEntity> exclude = {character, GetOwner()};
		TraceParam trace = new TraceParam();
		vector along = (to - from) * (0.03 / length);
		trace.Start = from + along;
		trace.End = to - along;
		trace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		trace.ExcludeArray = exclude;
		if (GetOwner().GetWorld().TraceMove(trace, null) < 1)
			return "Something is in the way of the wire";

		return string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	//! Item in the hand: ties the wire, then sets up the flare
	override void ActivateAction()
	{
		if (!m_CharacterOwner || m_iMode != EGadgetMode.IN_HAND || m_fSwing >= 0 || m_bCracked || IsSet())
			return;

		CharacterControllerComponent controller = m_CharacterOwner.GetCharacterController();
		if (controller.GetLifeState() != ECharacterLifeState.ALIVE || BFL_HandheldFlashlightComponent.IsLeftHandBusy(controller) || m_CharacterOwner.IsInVehicle())
			return;

		string problem;
		if (!FindSpot(m_CharacterOwner, GetAim(controller), m_vAskSpot, m_vAskNormal))
			problem = "Nothing to fix it to, aim at the ground, a wall or a tree";
		else if (m_eStage == BFL_ETripStage.WIRE_TIED)
			problem = CheckSpot(m_CharacterOwner, m_vAskSpot, m_vAskNormal);

		if (!problem.IsEmpty())
		{
			SCR_PopUpNotification popup = SCR_PopUpNotification.GetInstance();
			if (popup)
				popup.PopupMsg(problem, 2.5);

			return;
		}

		StartSwing();
		SCR_GadgetManagerComponent.GetGadgetManager(m_CharacterOwner).BFL_AskSwingChemlight(this);
	}

	//------------------------------------------------------------------------------------------------
	override protected void ReleaseSwing(notnull ChimeraCharacter character, vector direction)
	{
		SCR_GadgetManagerComponent.GetGadgetManager(character).BFL_AskPlaceTripFlare(this, m_vAskSpot, m_vAskNormal);
	}

	//------------------------------------------------------------------------------------------------
	//! It is never thrown
	override void Throw(notnull ChimeraCharacter character, vector direction)
	{
	}

	//------------------------------------------------------------------------------------------------
	//! Call on the server
	//! \param[in] character who sets it up
	//! \param[in] spot
	//! \param[in] normal of the surface there
	void Place(notnull ChimeraCharacter character, vector spot, vector normal)
	{
		if (m_bCracked || IsSet() || vector.Distance(character.GetOrigin(), spot) > SERVER_REACH || normal.LengthSq() < 0.5)
			return;

		normal.Normalize();
		if (m_eStage == BFL_ETripStage.CARRIED)
		{
			m_vPeg = spot;
			m_vPegNormal = normal;
			SetStage(BFL_ETripStage.WIRE_TIED);
			GetGame().GetCallqueue().Remove(CheckCarried);
			GetGame().GetCallqueue().CallLater(CheckCarried, 1000, true);
			return;
		}

		InventoryItemComponent item = InventoryItemComponent.Cast(GetOwner().FindComponent(InventoryItemComponent));
		InventoryStorageManagerComponent inventory = character.GetCharacterController().GetInventoryStorageManager();
		if (!item || !item.GetParentSlot() || !inventory || !CheckSpot(character, spot, normal).IsEmpty())
			return;

		m_vSpot = spot;
		m_vSpotNormal = normal;
		m_eStage = BFL_ETripStage.SET; // before it leaves the hand, so that it is not taken for a dropped one
		if (!inventory.TryRemoveItemFromStorage(GetOwner(), item.GetParentSlot().GetStorage()))
		{
			m_eStage = BFL_ETripStage.WIRE_TIED;
			return;
		}

		GetGame().GetCallqueue().Remove(CheckCarried);
		SetStage(BFL_ETripStage.SET);
		m_fArmed = 0;
		m_Ignored = null;
		m_mBefore.Clear();
		GetGame().GetCallqueue().Remove(CheckWire);
		GetGame().GetCallqueue().CallLater(CheckWire, WIRE_INTERVAL, true);
		SpawnWireActions();
	}

	//------------------------------------------------------------------------------------------------
	//! On the server
	protected void SpawnWireActions()
	{
		RemoveWireActions();
		if (m_sWirePrefab.IsEmpty())
			return;

		vector transform[4];
		vector from = GetPegEnd(m_vPeg, m_vPegNormal);
		GetFlareTransform(m_vSpot, m_vSpotNormal, from, transform);
		vector to = GetHook().Multiply4(transform);

		EntitySpawnParams params = new EntitySpawnParams();
		params.TransformMode = ETransformMode.WORLD;
		Math3D.DirectionAndUpMatrix((to - from).Normalized(), vector.Up, params.Transform);
		params.Transform[3] = from;
		m_WireActions = GetGame().SpawnEntityPrefab(Resource.Load(m_sWirePrefab), GetOwner().GetWorld(), params);
		if (!m_WireActions)
			return;

		BFL_TripWireComponent wire = BFL_TripWireComponent.Cast(m_WireActions.FindComponent(BFL_TripWireComponent));
		if (wire)
			wire.Setup(this, vector.Distance(from, to));
	}

	//------------------------------------------------------------------------------------------------
	//! On the server
	protected void RemoveWireActions()
	{
		if (m_WireActions)
			RplComponent.DeleteRplEntity(m_WireActions, false);

		m_WireActions = null;
	}

	//------------------------------------------------------------------------------------------------
	//! On the server: takes off the wire. Whoever does it gets the flare, or it stays there when they have no room.
	//! \param[in] character
	void Disarm(notnull ChimeraCharacter character)
	{
		if (!IsSet() || m_bCracked)
			return;

		GetGame().GetCallqueue().Remove(CheckWire);
		RemoveWireActions();
		SetStage(BFL_ETripStage.DISARMED);

		InventoryStorageManagerComponent inventory = character.GetCharacterController().GetInventoryStorageManager();
		if (inventory && inventory.TryInsertItem(GetOwner()))
			return;

		// It was exempt from being cleaned up while it was armed
		SCR_GarbageSystem garbage = SCR_GarbageSystem.GetByEntityWorld(GetOwner());
		if (garbage)
			garbage.Insert(GetOwner());
	}

	//------------------------------------------------------------------------------------------------
	protected void SetStage(BFL_ETripStage stage)
	{
		m_eStage = stage;
		Replication.BumpMe();
		OnTripReplicated();
	}

	//------------------------------------------------------------------------------------------------
	//! On the server, while the wire is tied but the flare still carried
	protected void CheckCarried()
	{
		if (m_eStage == BFL_ETripStage.WIRE_TIED && vector.Distance(GetOwner().GetRootParent().GetOrigin(), m_vPeg) <= GIVE_UP_DISTANCE)
			return;

		GetGame().GetCallqueue().Remove(CheckCarried);
		if (m_eStage == BFL_ETripStage.WIRE_TIED)
			SetStage(BFL_ETripStage.CARRIED);
	}

	//------------------------------------------------------------------------------------------------
	override protected void ModeSwitch(EGadgetMode mode, IEntity charOwner)
	{
		super.ModeSwitch(mode, charOwner);
		if (Replication.IsServer() && !m_bCracked)
		{
			// Taken down, or dropped halfway
			bool taken = IsPlaced() && mode != EGadgetMode.ON_GROUND;
			bool dropped = m_eStage == BFL_ETripStage.WIRE_TIED && mode == EGadgetMode.ON_GROUND;
			if (taken || dropped)
			{
				GetGame().GetCallqueue().Remove(CheckWire);
				RemoveWireActions();
				SetStage(BFL_ETripStage.CARRIED);
			}
		}

		UpdateWireView();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnTripReplicated()
	{
		if (!GetGame() || !GetGame().GetCallqueue())
			return;

		GetGame().GetCallqueue().Remove(ApplySet);
		if (IsPlaced())
			ApplySet(40);

		UpdateModel();
		UpdateWireView();
	}

	//------------------------------------------------------------------------------------------------
	//! Stands the flare up. It may still be in the hand on this machine, and the game lays it at the feet first.
	protected void ApplySet(int tries)
	{
		if (!IsPlaced())
			return;

		if (tries > 0)
			GetGame().GetCallqueue().CallLater(ApplySet, 50, false, tries - 1);

		if (GetOwner().GetParent())
			return;

		vector transform[4], now[4];
		GetFlareTransform(m_vSpot, m_vSpotNormal, GetPegEnd(m_vPeg, m_vPegNormal), transform);
		GetOwner().GetWorldTransform(now);
		if (vector.DistanceSq(now[3], transform[3]) < 0.000001 && vector.Dot(now[1], transform[1]) > 0.9999 && vector.Dot(now[2], transform[2]) > 0.9999)
			return;

		GetOwner().SetWorldTransform(transform);
		Physics body = GetOwner().GetPhysics();
		if (body)
			body.ChangeSimulationState(SimulationState.COLLISION);

		GetOwner().Update();
		UpdateWireView();
	}

	//------------------------------------------------------------------------------------------------
	//! The stake is not used on a wall
	protected void UpdateModel()
	{
		bool wall = IsPlaced() && IsWall(m_vSpotNormal);
		if (wall == m_bWallModel || System.IsConsoleApp())
			return;

		m_bWallModel = wall;
		string remap;
		if (m_bLitLook && !m_bBurntLook)
			remap = m_sLitRemap;

		Resource model = Resource.Load(GetLitModel());
		if (model && model.IsValid())
			GetOwner().SetObject(model.GetResource().ToVObject(), remap);
	}

	//------------------------------------------------------------------------------------------------
	override protected ResourceName GetLitModel()
	{
		if (m_bBurntLook)
		{
			if (m_bWallModel)
				return m_sBurntWallModel;

			return m_sBurntModel;
		}

		return GetSetModel(m_bWallModel);
	}

	//------------------------------------------------------------------------------------------------
	//! Peg and wire on this machine
	protected void UpdateWireView()
	{
		if (System.IsConsoleApp() || !GetGame() || !GetGame().GetWorld())
			return;

		if (m_eStage == BFL_ETripStage.CARRIED || m_eStage == BFL_ETripStage.DISARMED)
		{
			ClearView();
			return;
		}

		vector transform[4];
		if (!m_Peg)
			m_Peg = SpawnModel(PEG_MODEL, string.Empty);

		if (m_Peg)
		{
			GetPegTransform(m_vPeg, m_vPegNormal, transform);
			m_Peg.SetWorldTransform(transform);
			m_Peg.Update();
		}

		// It snaps when the flare goes off
		bool stretched = !m_bCracked && (IsSet() && !GetOwner().GetParent() || m_iMode == EGadgetMode.IN_HAND);
		vector from = GetPegEnd(m_vPeg, m_vPegNormal);
		vector to = GetOwner().CoordToParent(GetHook());
		float length = vector.Distance(from, to);
		if (!stretched || length > MAX_WIRE + 0.5 || length < 0.05)
		{
			ClearWire();
			return;
		}

		LayWire(from, to, length);
	}

	//------------------------------------------------------------------------------------------------
	//! Straight pieces of 5 m and 1 m, the last one overlaps
	protected void LayWire(vector from, vector to, float length)
	{
		vector transform[4];
		vector along = (to - from) / length;
		Math3D.DirectionAndUpMatrix(along, vector.Up, transform);
		int longs = length / 5;
		int shorts = Math.Ceil(length - longs * 5);
		int count = longs + shorts;
		// The kind of each piece depends on its place in the list, so the list is made again when that changes
		if (m_aWire.Count() != count)
		{
			ClearWire();
			for (int i = 0; i < count; i++)
			{
				ResourceName model = WIRE_SHORT_MODEL;
				if (i < longs)
					model = WIRE_LONG_MODEL;

				m_aWire.Insert(SpawnModel(model, string.Empty));
			}
		}

		foreach (int i, IEntity piece : m_aWire)
		{
			if (!piece)
				continue;

			float start = i * 5;
			if (i >= longs)
				start = Math.Max(Math.Min(longs * 5 + i - longs, length - 1), 0);

			transform[3] = from + along * start;
			piece.SetWorldTransform(transform);
			if (length < 1)
				piece.SetScale(length);

			piece.Update();
		}
	}

	//------------------------------------------------------------------------------------------------
	//! \return entity that only this machine has
	protected IEntity SpawnModel(ResourceName name, string remap)
	{
		Resource model = Resource.Load(name);
		if (!model || !model.IsValid())
			return null;

		IEntity entity = GetGame().SpawnEntity(GenericEntity, GetOwner().GetWorld());
		if (entity)
			entity.SetObject(model.GetResource().ToVObject(), remap);

		return entity;
	}

	//------------------------------------------------------------------------------------------------
	protected void ClearWire()
	{
		foreach (IEntity piece : m_aWire)
		{
			SCR_EntityHelper.DeleteEntityAndChildren(piece);
		}

		m_aWire.Clear();
	}

	//------------------------------------------------------------------------------------------------
	protected void ClearView()
	{
		ClearWire();
		SCR_EntityHelper.DeleteEntityAndChildren(m_Peg);
		m_Peg = null;
	}

	//------------------------------------------------------------------------------------------------
	protected void ClearGhost()
	{
		SCR_EntityHelper.DeleteEntityAndChildren(m_Ghost);
		m_Ghost = null;
		m_sGhostLook = string.Empty;
	}

	//------------------------------------------------------------------------------------------------
	override void UpdateHold(float timeSlice)
	{
		super.UpdateHold(timeSlice);
		if (m_eStage == BFL_ETripStage.WIRE_TIED)
			UpdateWireView();

		UpdateGhost();
	}

	//------------------------------------------------------------------------------------------------
	override protected void StopPose()
	{
		super.StopPose();
		ClearGhost();
	}

	//------------------------------------------------------------------------------------------------
	//! Shows the player where the next part goes
	protected void UpdateGhost()
	{
		bool held = m_iMode == EGadgetMode.IN_HAND && m_CharacterOwner && m_CharacterOwner == SCR_PlayerController.GetLocalControlledEntity();
		vector spot, normal;
		if (!held || m_fSwing >= 0 || m_fWeight < 1 || m_bCracked || IsSet() || m_CharacterOwner.IsInVehicle() || !FindSpot(m_CharacterOwner, GetAim(m_CharacterOwner.GetCharacterController()), spot, normal))
		{
			if (m_Ghost)
				ClearGhost();

			return;
		}

		vector transform[4];
		ResourceName model = PEG_MODEL;
		string remap = GHOST;
		if (m_eStage == BFL_ETripStage.CARRIED)
		{
			GetPegTransform(spot, normal, transform);
		}
		else
		{
			GetFlareTransform(spot, normal, GetPegEnd(m_vPeg, m_vPegNormal), transform);
			model = GetSetModel(IsWall(normal));

			if (!CheckSpot(m_CharacterOwner, spot, normal).IsEmpty())
				remap = GHOST_BLOCKED;
		}

		string look = model + remap;
		if (!m_Ghost || look != m_sGhostLook)
		{
			ClearGhost();
			m_Ghost = SpawnModel(model, remap);
			m_sGhostLook = look;
		}

		if (!m_Ghost)
			return;

		m_Ghost.SetWorldTransform(transform);
		m_Ghost.Update();
	}

	//------------------------------------------------------------------------------------------------
	//! On the server, for as long as the wire is up
	protected void CheckWire()
	{
		if (!IsSet() || m_bCracked)
		{
			GetGame().GetCallqueue().Remove(CheckWire);
			return;
		}

		m_fArmed += WIRE_INTERVAL * 0.001;
		if (m_fArmed < ARM_TIME)
			return;

		vector transform[4];
		vector from = GetPegEnd(m_vPeg, m_vPegNormal);
		GetFlareTransform(m_vSpot, m_vSpotNormal, from, transform);
		vector to = GetHook().Multiply4(transform);

		m_aNear.Clear();
		GetOwner().GetWorld().QueryEntitiesBySphere((from + to) * 0.5, vector.Distance(from, to) * 0.5 + QUERY_MARGIN, AddNear, null, EQueryEntitiesFlags.DYNAMIC);
		bool first = !m_Ignored;
		if (first)
			m_Ignored = new set<IEntity>();

		bool tripped;
		m_mNow.Clear();
		foreach (IEntity entity : m_aNear)
		{
			if (Touches(entity, from, to))
			{
				if (first)
					m_Ignored.Insert(entity);
				else if (!m_Ignored.Contains(entity))
					tripped = true;
			}
			else
			{
				int index = m_Ignored.Find(entity);
				if (index >= 0)
					m_Ignored.Remove(index);
			}

			m_mNow.Set(entity, entity.GetOrigin());
		}

		map<IEntity, vector> before = m_mBefore;
		m_mBefore = m_mNow;
		m_mNow = before;
		if (tripped)
			Ignite();
	}

	//------------------------------------------------------------------------------------------------
	protected bool AddNear(IEntity entity)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(entity);
		if (character)
		{
			CharacterControllerComponent controller = character.GetCharacterController();
			if (!character.IsInVehicle() && controller && controller.GetLifeState() != ECharacterLifeState.DEAD)
				m_aNear.Insert(entity);
		}
		else if (Vehicle.Cast(entity))
		{
			m_aNear.Insert(entity);
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	//! \return true when the wire between the two points is touched, or was crossed since the last check
	protected bool Touches(notnull IEntity entity, vector from, vector to)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(entity);
		if (!character)
			return TouchesBox(entity, from, to);

		vector feet = character.GetOrigin();
		vector wire = to - from;
		wire[1] = 0;
		vector offset = feet - from;
		offset[1] = 0;
		float lengthSq = Math.Max(wire.LengthSq(), 0.0001);
		float share = Math.Clamp(vector.Dot(offset, wire) / lengthSq, 0, 1);
		float height = Math.Lerp(from[1], to[1], share);
		float top = character.EyePosition()[1] + HEAD_ABOVE_EYES;
		if (character.GetCharacterController().GetStance() == ECharacterStance.PRONE)
			top = feet[1] + GetCrawlHeight();

		// Room to jump over it or to crawl below
		if (height < feet[1] + FOOT_HEIGHT || height > top)
			return false;

		if ((offset - wire * share).Length() < BODY_RADIUS)
			return true;

		vector last;
		if (!m_mBefore.Find(entity, last))
			return false;

		vector offsetBefore = last - from;
		vector step = feet - last;
		float side = wire[0] * offset[2] - wire[2] * offset[0];
		float sideBefore = wire[0] * offsetBefore[2] - wire[2] * offsetBefore[0];
		if (side * sideBefore >= 0)
			return false;

		// Where along the wire the way crosses it
		offsetBefore[1] = 0;
		step[1] = 0;
		vector crossing = offsetBefore + step * (sideBefore / (sideBefore - side));
		float along = vector.Dot(crossing, wire) / lengthSq;
		return along >= 0 && along <= 1;
	}

	//------------------------------------------------------------------------------------------------
	protected bool TouchesBox(notnull IEntity entity, vector from, vector to)
	{
		vector mins, maxs;
		entity.GetBounds(mins, maxs);
		vector start = entity.CoordToLocal(from);
		vector step = entity.CoordToLocal(to) - start;
		float enter = 0;
		float leave = 1;
		for (int i = 0; i < 3; i++)
		{
			if (Math.AbsFloat(step[i]) < 0.0001)
			{
				if (start[i] < mins[i] || start[i] > maxs[i])
					return false;

				continue;
			}

			float a = (mins[i] - start[i]) / step[i];
			float b = (maxs[i] - start[i]) / step[i];
			enter = Math.Max(enter, Math.Min(a, b));
			leave = Math.Min(leave, Math.Max(a, b));
		}

		return enter <= leave;
	}

	//------------------------------------------------------------------------------------------------
	//! On the server: sets it off when it is set up
	void Ignite()
	{
		if (!IsSet() || m_bCracked)
			return;

		GetGame().GetCallqueue().Remove(CheckWire);
		RemoveWireActions();
		OnToggleActive(true);
	}

	//------------------------------------------------------------------------------------------------
	override protected void ShowLit()
	{
		super.ShowLit();
		if (m_sStartEffect.IsEmpty() || GetAge() > FRESH_TIME || !IsBurning())
			return;

		ParticleEffectEntitySpawnParams params = new ParticleEffectEntitySpawnParams();
		params.TargetWorld = GetOwner().GetWorld();
		params.Parent = GetOwner();
		params.Transform[3] = m_vFlame;
		params.UseFrameEvent = true;
		ParticleEffectEntity.SpawnParticleEffect(m_sStartEffect, params);
	}

	//------------------------------------------------------------------------------------------------
	//! The can has melted away
	protected void ShowBurnt()
	{
		m_bBurntLook = true;
		Resource model = Resource.Load(GetLitModel());
		if (model && model.IsValid())
			GetOwner().SetObject(model.GetResource().ToVObject(), string.Empty);
	}

	//------------------------------------------------------------------------------------------------
	override protected void CheckBurning()
	{
		super.CheckBurning();
		if (m_fBurnDamage > 0 && IsBurning())
			BurnNearby();
	}

	//------------------------------------------------------------------------------------------------
	//! On the server
	protected void BurnNearby()
	{
		vector flame = GetFlamePosition();
		m_aNear.Clear();
		GetOwner().GetWorld().QueryEntitiesBySphere(flame, 2, AddNear, null, EQueryEntitiesFlags.DYNAMIC);
		foreach (IEntity entity : m_aNear)
		{
			ChimeraCharacter character = ChimeraCharacter.Cast(entity);
			if (!character)
				continue;

			// The body is about where the line from the feet to the eyes is
			vector feet = character.GetOrigin();
			vector body = character.EyePosition() - feet;
			float share = Math.Clamp(vector.Dot(flame - feet, body) / Math.Max(body.LengthSq(), 0.0001), 0, 1);
			if (vector.Distance(feet + body * share, flame) < BURN_DISTANCE)
				Burn(character, flame);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void Burn(notnull ChimeraCharacter character, vector flame)
	{
		SCR_CharacterDamageManagerComponent damage = SCR_CharacterDamageManagerComponent.Cast(character.GetDamageManager());
		if (!damage)
			return;

		array<HitZone> parts = {};
		damage.GetPhysicalHitZones(parts);
		damage.GetNearestHitZones(flame, parts, BURNT_PARTS);
		vector hit[3];
		hit[0] = flame;
		hit[1] = (character.GetOrigin() - GetOwner().GetOrigin()).Normalized();
		hit[2] = -hit[1];
		foreach (HitZone part : parts)
		{
			SCR_DamageContext context = new SCR_DamageContext(EDamageType.FIRE, m_fBurnDamage, hit, character, part, Instigator.CreateInstigator(GetOwner()), null, -1, -1);
			context.damageSource = GetOwner();
			damage.HandleDamage(context);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Light of the first seconds: catches, flares up, then burns evenly
	override protected float GetFlicker()
	{
		float age = GetAge();
		float share = 1;
		if (age < 0.4)
			share = Math.Lerp(0.15, 1.35, age / 0.4);
		else if (age < 1.6)
			share = Math.Lerp(1.35, 1, (age - 0.4) / 1.2);

		return share * super.GetFlicker();
	}

	//------------------------------------------------------------------------------------------------
	//! Lights that reach too far from the camera are not drawn
	protected void UpdateRadius()
	{
		vector camera[4];
		GetOwner().GetWorld().GetCurrentCamera(camera);
		float radius = Math.Clamp(MAX_LIGHT_REACH - vector.Distance(camera[3], GetOwner().GetOrigin()), MIN_LIGHT_RADIUS, m_fRadius);
		if (Math.AbsFloat(radius - m_fShownRadius) <= 2)
			return;

		m_fShownRadius = radius;
		m_Light.SetRadius(radius);
	}

	//------------------------------------------------------------------------------------------------
	override protected void UpdateLook()
	{
		if (m_Light)
			UpdateRadius();

		super.UpdateLook();
		if (m_bCracked && !IsBurning() && !m_bBurntLook && !m_sBurntModel.IsEmpty())
			ShowBurnt();

		if (m_bCracked && !m_aWire.IsEmpty())
			ClearWire();
	}

	//------------------------------------------------------------------------------------------------
	//! A set flare stays until it was used
	override float GetLitterTime(float lifetime)
	{
		if (IsSet() && (!m_bCracked || IsBurning()))
			return -1;

		return lifetime;
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnBurntOut()
	{
		SCR_GarbageSystem garbage = SCR_GarbageSystem.GetByEntityWorld(GetOwner());
		if (garbage)
			garbage.Insert(GetOwner());
	}

	//------------------------------------------------------------------------------------------------
	override bool RplLoad(ScriptBitReader reader)
	{
		if (!super.RplLoad(reader))
			return false;

		GetGame().GetCallqueue().Call(OnTripReplicated);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		ClearGhost();
		ClearView();
		if (Replication.IsServer())
			RemoveWireActions();

		if (GetGame() && GetGame().GetCallqueue())
		{
			GetGame().GetCallqueue().Remove(CheckWire);
			GetGame().GetCallqueue().Remove(CheckCarried);
			GetGame().GetCallqueue().Remove(ApplySet);
			GetGame().GetCallqueue().Remove(OnTripReplicated);
		}

		super.OnDelete(owner);
	}
}
