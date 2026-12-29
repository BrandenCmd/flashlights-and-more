[EntityEditorProps(category: "GameScripted/Gadgets", description: "Handheld flashlight, held beside the head or braced under a pistol", color: "0 0 255 255")]
class BFL_HandheldFlashlightComponentClass : SCR_FlashlightComponentClass
{
}

//! Flashlight that is only ever held in the left hand and shines where the character aims.
//! - Without a pistol it is a regular held gadget, raised beside the head.
//! - With a pistol out it is held in the outer fist of two crossed wrists, called "braced" here: the engine blocks firing while a gadget is held, so the flashlight is not a held
//!   gadget then. The pistol works as usual and the left arm is placed under the gun hand by BFL_ArmPose.
class BFL_HandheldFlashlightComponent : SCR_FlashlightComponent
{
	protected static const float BLEND_SPEED = 5;
	protected static const float STATE_CHECK_INTERVAL = 0.1;
	protected static const int BRACE_RETRY_CHECKS = 15;
	protected static const float BRACE_WANTED_TIME = 2000; // ms
	protected static const float TAIL_LENGTH = 0.075; // behind the item origin
	protected static const float TAIL_RADIUS = 0.019; // with a little room
	protected static const float MAX_LIFT = 0.08;
	protected static const float GROUND_NEAR_PLANE = 0.1;
	protected static const int LIT_CHECK_INTERVAL = 250; // ms

	[Attribute("0.125", UIWidgets.EditBox, desc: "Where the hand grips the flashlight, from the item origin towards the lens\n[m]", category: "Hold")]
	protected float m_fGripOffset;

	[Attribute("-0.24 0.04 0.17", UIWidgets.Coords, desc: "Held alone: middle of the grip from the head, along the aim (right, up, forward)\n[m]", category: "Hold")]
	protected vector m_vAloneGrip;

	[Attribute("-0.25 0.97 0", UIWidgets.Coords, desc: "Held alone: direction from the wrist to the knuckles, along the aim", category: "Hold")]
	protected vector m_vAloneFingers;

	[Attribute("-0.8 -0.6 0.1", UIWidgets.Coords, desc: "Held alone: direction of the elbow, along the aim", category: "Hold")]
	protected vector m_vAloneElbow;

	[Attribute("0.071 -0.01 0.13", UIWidgets.Coords, desc: "With a pistol: middle of the grip from the wrist of the gun hand, along the aim (right, up, forward)\n[m]", category: "Hold")]
	protected vector m_vPistolGrip;

	[Attribute("-0.1 1 0", UIWidgets.Coords, desc: "With a pistol: direction from the wrist to the knuckles, along the aim", category: "Hold")]
	protected vector m_vPistolFingers;

	[Attribute("0 -1 0", UIWidgets.Coords, desc: "With a pistol: direction of the elbow, along the aim", category: "Hold")]
	protected vector m_vPistolElbow;

	[Attribute("0.16 -0.08 0.1", UIWidgets.Coords, desc: "While the left hand is needed elsewhere, such as for a reload: flashlight from the upper chest, along the aim\n[m]", category: "Hold")]
	protected vector m_vTucked;

	[Attribute("", UIWidgets.ResourceNamePicker, desc: "Display copy for the machines of other players, who do not know what is inside somebody's pockets", params: "et", category: "Hold")]
	protected ResourceName m_sDisplayPrefab;

	//! Dropped by somebody who died, keeps shining until it is picked up
	[RplProp(onRplName: "ApplyLitOnGround")]
	protected bool m_bLitOnGround;

	protected bool m_bLitWhenDowned;
	protected bool m_bDisplayCopy;
	protected bool m_bBraced;
	protected bool m_bBraceWhenStored;
	protected float m_fBraceWantedUntil; // server, world time
	protected bool m_bBraceWantedLit;
	protected bool m_bLitWhenOut;
	protected int m_iBraceWait;
	protected float m_fWeight;
	protected float m_fPistolRaised;
	protected float m_fStateCheck;
	protected ref BFL_ArmPose m_Pose;

	//------------------------------------------------------------------------------------------------
	//! \return true when held under the gun hand together with a pistol
	bool IsBraced()
	{
		return m_bBraced;
	}

	//------------------------------------------------------------------------------------------------
	//! \return true when the character has a pistol in hand
	static bool IsPistolOut(ChimeraCharacter character)
	{
		if (!character || !character.GetCharacterController())
			return false;

		BaseWeaponManagerComponent weaponManager = character.GetCharacterController().GetWeaponManagerComponent();
		if (!weaponManager)
			return false;

		BaseWeaponComponent weapon = weaponManager.GetCurrentWeapon();
		return weapon && weapon.GetWeaponType() == EWeaponType.WT_HANDGUN;
	}

	//------------------------------------------------------------------------------------------------
	//! \return true when nothing but the regular standing, crouching or lying movement is going on
	static bool CanBrace(ChimeraCharacter character)
	{
		if (!IsPistolOut(character) || character.IsInVehicle())
			return false;

		CharacterControllerComponent controller = character.GetCharacterController();
		return controller.GetLifeState() == ECharacterLifeState.ALIVE && !controller.IsClimbing() && !controller.IsSwimming();
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsLocalPlayerFlashlight()
	{
		return m_CharacterOwner && m_CharacterOwner == SCR_PlayerController.GetLocalControlledEntity();
	}

	//------------------------------------------------------------------------------------------------
	//! Call on the machine that controls the character
	void RequestBraced(bool state, notnull ChimeraCharacter character)
	{
		SCR_GadgetManagerComponent gadgetManager = SCR_GadgetManagerComponent.GetGadgetManager(character);
		if (!gadgetManager || m_bBraced == state)
			return;

		ApplyBraced(state);
		gadgetManager.BFL_AskSetBraced(this, state);
	}

	//------------------------------------------------------------------------------------------------
	//! Call on the server
	void SetBracedServer(bool state)
	{
		m_fBraceWantedUntil = 0;
		if (state)
		{
			m_fBraceWantedUntil = GetOwner().GetWorld().GetWorldTime() + BRACE_WANTED_TIME;
			m_bBraceWantedLit = m_bActivated || m_bLitWhenOut;
			if (m_iMode == EGadgetMode.IN_HAND)
				return;
		}

		ApplyBraced(state);
	}

	//------------------------------------------------------------------------------------------------
	//! The request of another player gets here before the game has put the flashlight away on this side
	protected void BraceWanted()
	{
		ChimeraCharacter character = FindCarrier();
		if (!character || m_iMode != EGadgetMode.IN_STORAGE || GetOwner().GetWorld().GetWorldTime() > m_fBraceWantedUntil)
			return;

		if (character.GetCharacterController().GetLifeState() != ECharacterLifeState.ALIVE)
			return;

		ApplyBraced(true);
		if (m_bActivated != m_bBraceWantedLit)
			OnToggleActive(m_bBraceWantedLit);
	}

	//------------------------------------------------------------------------------------------------
	//! Tells the other machines, by way of the character, whether to show a braced flashlight
	protected void PublishBraced(ChimeraCharacter character)
	{
		if (m_bDisplayCopy || !character || !Replication.IsServer())
			return;

		SCR_GadgetManagerComponent gadgetManager = SCR_GadgetManagerComponent.GetGadgetManager(character);
		if (!gadgetManager)
			return;

		if (m_bBraced)
			gadgetManager.BFL_SetBracedDisplay(m_sDisplayPrefab, m_bActivated);
		else
			gadgetManager.BFL_SetBracedDisplay(ResourceName.Empty, false);
	}

	//------------------------------------------------------------------------------------------------
	//! Turns this entity, spawned on this machine only, into a stand-in for a flashlight braced by another player
	void StartDisplay(notnull ChimeraCharacter character)
	{
		m_bDisplayCopy = true;
		m_bBraced = true;
		m_CharacterOwner = character;
		if (m_Light)
			m_Light.SetNearPlane(m_fLightNearPlaneHand);

		StartPose();
	}

	//------------------------------------------------------------------------------------------------
	//! The arm returns to the regular animation, then the stand-in deletes itself
	void StopDisplay()
	{
		m_bBraced = false;
		if (m_bActivated)
			OnToggleActive(false);

		GetOwner().ClearFlags(EntityFlags.VISIBLE, true);
	}

	//------------------------------------------------------------------------------------------------
	override void OnToggleActive(bool state)
	{
		// Other players may get to know a stored flashlight by looking into the pocket, their stand-in is lit instead
		// On the server the owner may have it out already, so it is lit as soon as it is out here as well
		m_bLitWhenOut = state && !m_bDisplayCopy && m_iMode == EGadgetMode.IN_STORAGE;
		if (m_bLitWhenOut)
			return;

		// Switched off by hand, so it stays off the next time it is taken out. Being put away lit also ends up here.
		bool putAway = m_bActivated && (m_iMode == EGadgetMode.IN_STORAGE || m_iMode == EGadgetMode.ON_GROUND);
		if (!state && !putAway)
			m_bLastLightState = false;

		super.OnToggleActive(state);

		if (m_bBraced)
			PublishBraced(m_CharacterOwner);
	}

	//------------------------------------------------------------------------------------------------
	override bool RplSave(ScriptBitWriter writer)
	{
		if (!m_bBraced)
			return super.RplSave(writer);

		// Braced is known to the owner and the server only, for everybody else the item itself is still in the pocket
		EGadgetMode mode = m_iMode;
		bool activated = m_bActivated;
		m_iMode = EGadgetMode.IN_STORAGE;
		m_bActivated = false;
		bool result = super.RplSave(writer);
		m_iMode = mode;
		m_bActivated = activated;
		return result;
	}

	//------------------------------------------------------------------------------------------------
	override bool RplLoad(ScriptBitReader reader)
	{
		if (!super.RplLoad(reader))
			return false;

		if (m_bActivated && m_iMode == EGadgetMode.ON_GROUND) // joined after it was dropped
		{
			m_bLitOnGround = true;
			ApplyLitOnGround();
		}

		return true;
	}

	//------------------------------------------------------------------------------------------------
	protected ChimeraCharacter FindCarrier()
	{
		IEntity parent = GetOwner().GetParent();
		while (parent)
		{
			ChimeraCharacter character = ChimeraCharacter.Cast(parent);
			if (character)
				return character;

			parent = parent.GetParent();
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	protected void ApplyBraced(bool state)
	{
		if (m_bBraced == state)
			return;

		ChimeraCharacter character = FindCarrier();
		if (state && !character)
			return;

		m_bBraced = state;
		if (state)
			OnModeChanged(EGadgetMode.IN_SLOT, character); // same rules as a stock flashlight on a vest: lit, visible, not in the way of the weapon
		else if (m_iMode == EGadgetMode.IN_SLOT)
			OnModeChanged(EGadgetMode.IN_STORAGE, character);

		PublishBraced(character);
	}

	//------------------------------------------------------------------------------------------------
	override void OnModeChanged(EGadgetMode mode, IEntity charOwner)
	{
		if (m_bActivated && IsHeld() && IsOwnerDown())
			m_bLitWhenDowned = true;

		if (m_bBraced && mode != EGadgetMode.IN_SLOT) // dropped, moved or taken by something else
		{
			m_bBraced = false;
			PublishBraced(m_CharacterOwner);
		}

		// The game lets go of it when somebody holding nothing else is knocked out
		if (mode != EGadgetMode.ON_GROUND)
			SetLitOnGround(false);
		else if (m_bLitWhenDowned)
			SetLitOnGround(true);

		if (m_bLitOnGround)
			m_bActivated = false; // no switching off in between

		super.OnModeChanged(mode, charOwner);
		if (!IsOwnerDown()) // on the ground or with somebody else
			m_bLitWhenDowned = false;

		ApplyLitOnGround();
	}

	//------------------------------------------------------------------------------------------------
	//! \return true when the character carrying this is dead or unconscious
	protected bool IsOwnerDown()
	{
		return m_CharController && m_CharController.GetLifeState() != ECharacterLifeState.ALIVE;
	}

	//------------------------------------------------------------------------------------------------
	protected void SetLitOnGround(bool state)
	{
		if (m_bLitOnGround == state || !Replication.IsServer())
			return;

		m_bLitOnGround = state;
		Replication.BumpMe();
	}

	//------------------------------------------------------------------------------------------------
	protected void ApplyLitOnGround()
	{
		GetGame().GetCallqueue().Remove(KeepLitOnGround);
		if (!m_bLitOnGround || m_iMode != EGadgetMode.ON_GROUND)
			return;

		m_bActivated = true;
		m_bLastLightState = true;
		EnableLight();
		if (m_Light)
			m_Light.SetNearPlane(GROUND_NEAR_PLANE);

		GetGame().GetCallqueue().CallLater(KeepLitOnGround, LIT_CHECK_INTERVAL, true);
	}

	//------------------------------------------------------------------------------------------------
	//! The engine turns the light off when the item becomes inactive, such as when it comes to rest
	protected void KeepLitOnGround()
	{
		if (!m_Light || m_Light.IsEnabled())
			return;

		EnableLight();
		m_Light.SetNearPlane(GROUND_NEAR_PLANE);
	}

	//------------------------------------------------------------------------------------------------
	//! Lets go of the flashlight of somebody who died. Call on the server.
	protected void DropLit()
	{
		ChimeraCharacter character = FindCarrier();
		InventoryItemComponent item = InventoryItemComponent.Cast(GetOwner().FindComponent(InventoryItemComponent));
		if (!character || !item || !item.GetParentSlot())
			return;

		InventoryStorageManagerComponent inventory = character.GetCharacterController().GetInventoryStorageManager();
		if (!inventory || !inventory.TryRemoveItemFromStorage(GetOwner(), item.GetParentSlot().GetStorage()))
		{
			SetLitOnGround(false);
			if (m_bBraced)
				SetBracedServer(false);
		}
	}

	//------------------------------------------------------------------------------------------------
	override protected void ModeSwitch(EGadgetMode mode, IEntity charOwner)
	{
		super.ModeSwitch(mode, charOwner);

		if (m_Light && m_bBraced)
			m_Light.SetNearPlane(m_fLightNearPlaneHand);

		if (IsHeld())
			StartPose();

		if (m_bLitWhenOut && !m_bActivated && IsHeld())
			OnToggleActive(true);

		if (mode == EGadgetMode.IN_STORAGE && m_bBraceWhenStored)
			GetGame().GetCallqueue().Call(BraceStored);

		m_bBraceWhenStored = false;

		if (mode == EGadgetMode.IN_STORAGE && m_fBraceWantedUntil > 0)
			GetGame().GetCallqueue().Call(BraceWanted);
		else if (mode != EGadgetMode.IN_SLOT)
			m_fBraceWantedUntil = 0;
	}

	//------------------------------------------------------------------------------------------------
	protected void BraceStored()
	{
		ChimeraCharacter character = FindCarrier();
		if (m_iMode == EGadgetMode.IN_STORAGE && CanBrace(character))
			RequestBraced(true, character);
	}

	//------------------------------------------------------------------------------------------------
	override void UpdateVisibility(EGadgetMode mode)
	{
		if (!m_bBraced)
		{
			super.UpdateVisibility(mode);
			return;
		}

		InventoryItemComponent item = InventoryItemComponent.Cast(GetOwner().FindComponent(InventoryItemComponent));
		if (item)
			item.ShowOwner();
	}

	//------------------------------------------------------------------------------------------------
	override protected void OnOwnerLifeStateChanged(ECharacterLifeState previousLifeState, ECharacterLifeState newLifeState)
	{
		super.OnOwnerLifeStateChanged(previousLifeState, newLifeState);

		if (newLifeState == ECharacterLifeState.ALIVE)
		{
			m_bLitWhenDowned = false;
			return;
		}

		if (IsHeld())
			m_bLitWhenDowned = m_bActivated;

		if (newLifeState == ECharacterLifeState.DEAD && m_bLitWhenDowned)
		{
			// Whoever loses consciousness first puts it away, it still falls down lit on death
			if (Replication.IsServer() && !m_bLitOnGround)
			{
				SetLitOnGround(true);
				GetGame().GetCallqueue().Call(DropLit);
			}

			return;
		}

		if (!m_bBraced)
			return;

		if (Replication.IsServer())
			SetBracedServer(false);
		else
			ApplyBraced(false);
	}

	//------------------------------------------------------------------------------------------------
	//! The light is fixed to the flashlight, which itself follows the aim
	override void Update(float timeSlice)
	{
		DeactivateGadgetUpdate();
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsHeld()
	{
		return m_bBraced || m_iMode == EGadgetMode.IN_HAND;
	}

	//------------------------------------------------------------------------------------------------
	protected void StartPose()
	{
		if (!m_CharacterOwner)
			return;

		if (!m_Pose || m_Pose.GetCharacter() != m_CharacterOwner)
		{
			StopPose();
			m_Pose = new BFL_ArmPose(m_CharacterOwner);
			m_fWeight = 0;
		}

		SetEventMask(GetOwner(), EntityEvent.POSTFRAME);
		GetOwner().SetFlags(EntityFlags.ACTIVE, false);
	}

	//------------------------------------------------------------------------------------------------
	protected void StopPose()
	{
		ClearEventMask(GetOwner(), EntityEvent.POSTFRAME);
		if (m_Pose)
			m_Pose.Reset();

		m_Pose = null;
		m_fWeight = 0;
		if (m_bDisplayCopy && !m_bBraced)
			GetGame().GetCallqueue().Call(SCR_EntityHelper.DeleteEntityAndChildren, GetOwner());
	}

	//------------------------------------------------------------------------------------------------
	//! \return true when an animation needs the left hand
	static bool IsLeftHandBusy(notnull CharacterControllerComponent controller)
	{
		return controller.IsReloading() || controller.IsUsingItem() || controller.IsPlayingItemGesture() || controller.IsPlayingGesture()
			|| controller.IsChangingItem() || controller.IsMeleeAttack() || controller.GetInspect() || controller.IsClimbing() || controller.IsFalling();
	}

	//------------------------------------------------------------------------------------------------
	//! Keeps the way of holding in line with the weapon in hand. Runs only for the local player.
	protected void UpdateHoldType()
	{
		// The server decides what happens to it then. Asking could get there before the death does, and it would not fall down lit
		if (IsOwnerDown())
			return;

		SCR_GadgetManagerComponent gadgetManager = SCR_GadgetManagerComponent.GetGadgetManager(m_CharacterOwner);
		// Interrupting a weapon change makes the character drop the flashlight
		if (!gadgetManager || m_CharacterOwner.GetCharacterController().IsChangingItem())
			return;

		// Another animation may have stopped the hand from letting go, in that case ask again
		if (m_bBraceWhenStored)
		{
			m_iBraceWait--;
			if (m_iBraceWait <= 0)
				m_bBraceWhenStored = false;
		}

		if (m_bBraced && !CanBrace(m_CharacterOwner))
		{
			ChimeraCharacter character = m_CharacterOwner;
			bool handsFree = !IsPistolOut(character) && !character.GetCharacterController().GetWeaponManagerComponent().GetCurrentWeapon();
			RequestBraced(false, character);
			if (handsFree)
				gadgetManager.SetGadgetMode(GetOwner(), EGadgetMode.IN_HAND);
		}
		else if (!m_bBraced && m_iMode == EGadgetMode.IN_HAND && !m_bBraceWhenStored && CanBrace(m_CharacterOwner))
		{
			gadgetManager.SetGadgetMode(GetOwner(), EGadgetMode.IN_STORAGE);
			m_bBraceWhenStored = true;
			m_iBraceWait = BRACE_RETRY_CHECKS;
		}
	}

	//------------------------------------------------------------------------------------------------
	override void EOnPostFrame(IEntity owner, float timeSlice)
	{
		if (!m_Pose || !m_Pose.GetCharacter())
		{
			StopPose();
			return;
		}

		if (IsHeld() && IsLocalPlayerFlashlight())
		{
			m_fStateCheck -= timeSlice;
			if (m_fStateCheck <= 0)
			{
				m_fStateCheck = STATE_CHECK_INTERVAL;
				UpdateHoldType();
			}
		}

		if (!m_Pose || !m_Pose.IsValid() || System.IsConsoleApp())
			return;

		ChimeraCharacter character = ChimeraCharacter.Cast(m_Pose.GetCharacter());
		CharacterControllerComponent controller = character.GetCharacterController();

		bool held = IsHeld() && m_CharacterOwner == character;
		float goal;
		if (held && !IsLeftHandBusy(controller) && controller.GetLifeState() == ECharacterLifeState.ALIVE)
			goal = 1;

		if (m_fWeight < goal)
			m_fWeight = Math.Min(m_fWeight + timeSlice * BLEND_SPEED, goal);
		else
			m_fWeight = Math.Max(m_fWeight - timeSlice * BLEND_SPEED, goal);

		if (m_bBraced && controller.IsWeaponRaised() && controller.GetStance() != ECharacterStance.PRONE)
			m_fPistolRaised = Math.Min(m_fPistolRaised + timeSlice * BLEND_SPEED, 1);
		else
			m_fPistolRaised = Math.Max(m_fPistolRaised - timeSlice * BLEND_SPEED, 0);

		if (!held && m_fWeight <= 0)
		{
			StopPose();
			return;
		}

		UpdatePose(character, controller, held);
	}

	//------------------------------------------------------------------------------------------------
	//! The flashlight lies along the outside of the gun arm. Raises it where a higher elbow would push into it.
	//! \param[in] grip middle of the grip
	//! \param[in] aim axes of the aim, all in character space
	//! \return middle of the grip with the flashlight on top of the arm
	protected vector LiftOffGunArm(notnull Animation animation, vector grip, vector aim[4])
	{
		vector joints[3], bone[4];
		array<string> names = {"RightArm", "RightForeArm", "RightHand"};
		foreach (int i, string name : names)
		{
			animation.GetBoneMatrix(animation.GetBoneIndex(name), bone);
			joints[i] = bone[3] - grip;
		}

		float lift;
		for (int step = 0; step <= 20; step++)
		{
			// Sleeve thickness: upper arm, elbow, wrist
			vector center;
			float radius;
			if (step < 10)
			{
				center = vector.Lerp(joints[0], joints[1], step * 0.1);
				radius = 0.06 - 0.0008 * step;
			}
			else
			{
				center = vector.Lerp(joints[1], joints[2], (step - 10) * 0.1);
				radius = 0.052 - 0.0018 * (step - 10);
			}

			radius += TAIL_RADIUS;
			float side = vector.Dot(center, aim[0]);
			float behind = Math.Max(0, -(m_fGripOffset + TAIL_LENGTH) - vector.Dot(center, aim[2]));
			float room = radius * radius - side * side - behind * behind;
			if (room > 0)
				lift = Math.Max(lift, vector.Dot(center, aim[1]) + Math.Sqrt(room));
		}

		return grip + aim[1] * Math.Min(lift, MAX_LIFT);
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdatePose(notnull ChimeraCharacter character, notnull CharacterControllerComponent controller, bool held)
	{
		// Aim in character space
		vector world[4], aim[4], local[4];
		character.GetWorldTransform(world);
		vector angles = controller.GetInputContext().GetAimingAngles() * Math.RAD2DEG;
		Math3D.AnglesToMatrix(Vector(angles[0], angles[1], 0), aim);
		for (int i = 0; i < 3; i++)
		{
			local[i] = aim[i].InvMultiply3(world);
		}

		Animation animation = character.GetAnimation();
		vector alone[4], hand[4], anchor[4];
		animation.GetBoneMatrix(animation.GetBoneIndex("Head"), anchor);
		BFL_ArmPose.HandFromGrip(local[2], m_vAloneFingers.Multiply3(local), anchor[3] + m_vAloneGrip.Multiply3(local), alone);
		Math3D.MatrixCopy(alone, hand);
		vector elbow = m_vAloneElbow;

		// Under a raised pistol. A lowered one is out of reach for the left hand, and lying down leaves no room for the arm
		// below the gun: the flashlight is held beside the head then
		if (m_fPistolRaised > 0)
		{
			vector pistol[4];
			float raised = m_fPistolRaised * m_fPistolRaised * (3 - 2 * m_fPistolRaised);
			animation.GetBoneMatrix(animation.GetBoneIndex("RightHand"), anchor);
			// A hand that is out of reach slides back along the gun hand, not into it
			vector grip = anchor[3] + m_vPistolGrip.Multiply3(local);
			for (int step = 0; step < 3; step++)
			{
				vector lifted = LiftOffGunArm(animation, grip, local);
				BFL_ArmPose.HandFromGrip(local[2], m_vPistolFingers.Multiply3(local), lifted, pistol);
				float missing = m_Pose.GetMissingReach(pistol, -local[2]);
				if (missing <= 0)
					break;

				grip = grip - local[2] * missing;
			}

			BFL_ArmPose.Blend(alone, pistol, raised, hand);
			elbow = vector.Lerp(m_vAloneElbow, m_vPistolElbow, raised);
		}

		vector item[4];
		float weight = m_fWeight * m_fWeight * (3 - 2 * m_fWeight);
		m_Pose.Apply(hand, elbow.Multiply3(local), weight, true);
		if (!held)
			return;

		BFL_ArmPose.ItemFromHand(hand, m_fGripOffset, item);
		if (m_bBraced && m_fWeight < 1)
		{
			// The left hand is on its way from or to something else: keep the flashlight under the arm meanwhile
			vector tucked[4], blended[4];
			animation.GetBoneMatrix(animation.GetBoneIndex("Spine5"), anchor);
			BFL_ArmPose.MatrixFromYX(local[2], local[0], anchor[3] + m_vTucked.Multiply3(local), tucked);
			BFL_ArmPose.Blend(tucked, item, weight, blended);
			Math3D.MatrixCopy(blended, item);
		}

		vector itemWorld[4];
		Math3D.MatrixMultiply4(world, item, itemWorld);
		GetOwner().SetWorldTransform(itemWorld);
		GetOwner().Update();
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		if (m_Pose)
			m_Pose.Reset();

		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Remove(KeepLitOnGround);

		super.OnDelete(owner);
	}
}
