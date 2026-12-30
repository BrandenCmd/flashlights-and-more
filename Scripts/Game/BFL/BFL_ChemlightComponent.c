//! One point of the way a chemlight fades
[BaseContainerProps()]
class BFL_ChemlightFade
{
	[Attribute("0", UIWidgets.EditBox, desc: "Time since it was cracked\n[min]")]
	float m_fMinutes;

	[Attribute("1", UIWidgets.EditBox, desc: "Share of the brightness it started with", params: "0 1")]
	float m_fBrightness;
}

[EntityEditorProps(category: "GameScripted/Gadgets", description: "Chemlight that is cracked once, then shines until it is used up", color: "0 0 255 255")]
class BFL_ChemlightComponentClass : SCR_GadgetComponentClass
{
}

//! Light stick held in the left hand. The gadget key cracks it, the same key throws it once it shines. It cannot be switched off.
//! Only the time it was cracked is replicated, every machine works out the brightness from that.
class BFL_ChemlightComponent : SCR_GadgetComponent
{
	protected static const float BLEND_SPEED = 5;
	protected static const int LOOK_INTERVAL = 100; // ms
	protected static const int REST_INTERVAL = 200; // ms, while it lies still
	protected static const float AIM_SHARE = 0.5; // how far the hand follows the aim up and down
	protected static const float SWING_TIME = 0.55;
	protected static const float SWING_RELEASE = 0.36;
	protected static const float THROW_SPEED = 11;
	protected static const float THROW_LIFT = 2.5;
	protected static const float THROW_START = 0.45; // in front of the eyes
	protected static const int SETTLE_INTERVAL = 50; // ms
	protected static const float CATCH_HEIGHT = 0.03; // m
	protected static const float FLAT = 0.1; // up part of its long axis when it lies flat
	protected static const float LOWER_DISTANCE = 0.06; // m, gap that is closed when it lies still
	protected static const float SETTLE_SPEED = 0.25;
	protected static const float SETTLE_TURN = 0.3; // rad/s, it can still tip over above this
	protected static const float SETTLE_TIMEOUT = 15; // s
	protected static const float MAX_LITTER_TIME = 7200; // s

	[Attribute("", UIWidgets.Object, desc: "How the brightness changes over time. It goes out at the last point.", category: "Chemlight")]
	protected ref array<ref BFL_ChemlightFade> m_aFade;

	[Attribute("1 1 1", UIWidgets.Coords, desc: "Color of the light it casts", category: "Chemlight")]
	protected vector m_vLightColor;

	[Attribute("3", UIWidgets.EditBox, desc: "Light value just after it was cracked", category: "Chemlight")]
	protected float m_fLightValue;

	[Attribute("100", UIWidgets.EditBox, desc: "Emissive multiplier of the tube just after it was cracked", category: "Chemlight")]
	protected float m_fGlow;

	[Attribute("0.12", UIWidgets.EditBox, desc: "How far above a stick on the ground its light sits, so that the ground around it is lit\n[m]", category: "Chemlight")]
	protected float m_fGroundLift;

	[Attribute("0.092", UIWidgets.EditBox, desc: "How far the middle of the stick is above the middle of the grip\n[m]", category: "Hold")]
	protected float m_fGripOffset;

	[Attribute("-0.15 -0.28 0.43", UIWidgets.Coords, desc: "Middle of the grip from the head, along the aim (right, up, forward)\n[m]", category: "Hold")]
	protected vector m_vGrip;

	[Attribute("0.1 1 0.2", UIWidgets.Coords, desc: "Direction the round end points to, along the aim", category: "Hold")]
	protected vector m_vStick;

	[Attribute("0.2 0.2 1", UIWidgets.Coords, desc: "Rough direction from the wrist to the knuckles, along the aim. The hand is then turned in line with the forearm.", category: "Hold")]
	protected vector m_vFingers;

	[Attribute("-0.35 -1 -0.2", UIWidgets.Coords, desc: "Direction of the elbow, along the aim", category: "Hold")]
	protected vector m_vElbow;

	[Attribute("-0.3 0.06 0.02", UIWidgets.Coords, desc: "Grip at the back of a throw, from the head\n[m]", category: "Hold")]
	protected vector m_vSwingBack;

	[Attribute("-0.12 0.06 0.52", UIWidgets.Coords, desc: "Grip at the end of a throw, from the head\n[m]", category: "Hold")]
	protected vector m_vSwingFront;

	[RplProp(onRplName: "OnCrackedReplicated")]
	protected bool m_bCracked;

	[RplProp(onRplName: "OnCrackedReplicated")]
	protected WorldTimestamp m_CrackedAt;

	protected LightEntity m_Light;
	protected ParametricMaterialInstanceComponent m_Tube;
	protected float m_fShownBrightness = -1;
	protected int m_iLookInterval; // ms
	protected float m_fWeight;
	protected float m_fSwing = -1; // s since the throw began
	protected bool m_bReleased;
	protected vector m_vFlightPoint; // where it was at the last check
	protected float m_fFlight; // s since it was thrown, on the server
	protected ref BFL_ArmPose m_Pose;
	protected BFL_ChemlightTicker m_Ticker;

	//------------------------------------------------------------------------------------------------
	//! \return true once it was cracked, also when it is used up
	override bool IsToggledOn()
	{
		return m_bCracked;
	}

	//------------------------------------------------------------------------------------------------
	override EGadgetType GetType()
	{
		return EGadgetType.SPECIALIST_ITEM;
	}

	//------------------------------------------------------------------------------------------------
	//! \return seconds since it was cracked
	float GetAge()
	{
		ChimeraWorld world = ChimeraWorld.CastFrom(GetOwner().GetWorld());
		if (!m_bCracked || !world)
			return 0;

		return Math.Max(world.GetServerTimestamp().DiffSeconds(m_CrackedAt), 0);
	}

	//------------------------------------------------------------------------------------------------
	//! \return seconds until it goes out
	float GetTimeLeft()
	{
		if (!m_bCracked || !m_aFade || m_aFade.IsEmpty())
			return 0;

		return Math.Max(m_aFade[m_aFade.Count() - 1].m_fMinutes * 60 - GetAge(), 0);
	}

	//------------------------------------------------------------------------------------------------
	//! \return share of the full brightness, 0 when it does not shine
	float GetBrightness()
	{
		if (GetTimeLeft() <= 0)
			return 0;

		float minutes = GetAge() / 60;
		BFL_ChemlightFade from = m_aFade[0];
		foreach (BFL_ChemlightFade to : m_aFade)
		{
			float span = to.m_fMinutes - from.m_fMinutes;
			if (minutes <= to.m_fMinutes && span > 0)
				return Math.Lerp(from.m_fBrightness, to.m_fBrightness, (minutes - from.m_fMinutes) / span);

			from = to;
		}

		return 0;
	}

	//------------------------------------------------------------------------------------------------
	//! \return which control hints belong to it
	BFL_EHintItem GetHintItem()
	{
		return BFL_EHintItem.CHEMLIGHT;
	}

	//------------------------------------------------------------------------------------------------
	//! \return true when the key does the second thing, such as throwing it
	bool IsSecondStep()
	{
		return m_bCracked;
	}

	//------------------------------------------------------------------------------------------------
	//! \return share of its brightness it has at this moment, for a flame that flickers
	protected float GetFlicker()
	{
		return 1;
	}

	//------------------------------------------------------------------------------------------------
	//! \return where the light shines from
	protected vector GetLightPosition()
	{
		vector position = GetOwner().GetOrigin();
		if (m_iMode == EGadgetMode.ON_GROUND)
			position = position + vector.Up * m_fGroundLift;

		return position;
	}

	//------------------------------------------------------------------------------------------------
	protected void PlayUseSound()
	{
		SCR_SoundManagerModule.CreateAndPlayAudioSource(GetOwner(), SCR_SoundEvent.SOUND_FLASHLIGHT_ON);
	}

	//------------------------------------------------------------------------------------------------
	//! Item in the hand: cracks it, or throws it when that was done before
	override void ActivateAction()
	{
		if (!m_CharacterOwner || m_iMode != EGadgetMode.IN_HAND || m_fSwing >= 0)
			return;

		CharacterControllerComponent controller = m_CharacterOwner.GetCharacterController();
		if (controller.GetLifeState() != ECharacterLifeState.ALIVE || BFL_HandheldFlashlightComponent.IsLeftHandBusy(controller))
			return;

		if (!m_bCracked)
		{
			ToggleActive(true, SCR_EUseContext.FROM_ACTION);
			return;
		}

		SCR_GadgetManagerComponent gadgetManager = SCR_GadgetManagerComponent.GetGadgetManager(m_CharacterOwner);
		if (!gadgetManager)
			return;

		StartSwing();
		gadgetManager.BFL_AskSwingChemlight(this);
	}

	//------------------------------------------------------------------------------------------------
	//! Runs on every machine that knows the item
	override void OnToggleActive(bool state)
	{
		if (!state)
			return;

		PlayUseSound();
		ChimeraWorld world = ChimeraWorld.CastFrom(GetOwner().GetWorld());
		if (m_bCracked || !world)
			return;

		m_bCracked = true;
		m_CrackedAt = world.GetServerTimestamp();
		if (Replication.IsServer())
			Replication.BumpMe();

		StartLook();
	}

	//------------------------------------------------------------------------------------------------
	protected void OnCrackedReplicated()
	{
		StartLook();
	}

	//------------------------------------------------------------------------------------------------
	//! \return time between two updates of the light, longer when it lies still
	protected int GetLookInterval()
	{
		if (m_iMode != EGadgetMode.ON_GROUND)
			return LOOK_INTERVAL;

		Physics body = GetOwner().GetPhysics();
		if (body && body.IsActive())
			return LOOK_INTERVAL;

		return REST_INTERVAL;
	}

	//------------------------------------------------------------------------------------------------
	//! Keeps light and tube up to date for as long as there is something to see
	protected void StartLook()
	{
		if (System.IsConsoleApp() || !GetGame() || !GetGame().GetCallqueue())
			return;

		GetGame().GetCallqueue().Remove(UpdateLook);
		m_fShownBrightness = -1;
		m_iLookInterval = GetLookInterval();
		UpdateLook();
		if (m_bCracked && m_iMode != EGadgetMode.IN_STORAGE && GetTimeLeft() > 0)
			GetGame().GetCallqueue().CallLater(UpdateLook, m_iLookInterval, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdateLook()
	{
		float brightness;
		if (m_iMode != EGadgetMode.IN_STORAGE)
			brightness = GetBrightness();

		if (brightness <= 0)
		{
			if (m_Light)
				m_Light.SetEnabled(false);

			if (m_Tube)
				m_Tube.SetEmissiveMultiplier(0);

			GetGame().GetCallqueue().Remove(UpdateLook);
			return;
		}

		int interval = GetLookInterval();
		if (interval != m_iLookInterval)
		{
			m_iLookInterval = interval;
			GetGame().GetCallqueue().Remove(UpdateLook);
			GetGame().GetCallqueue().CallLater(UpdateLook, m_iLookInterval, true);
		}

		// The engine turns the light off when the item becomes inactive, such as when it comes to rest
		if (m_Light && !m_Light.IsEnabled())
			m_Light.SetEnabled(true);

		brightness = brightness * GetFlicker();
		if (Math.AbsFloat(brightness - m_fShownBrightness) > 0.005 * brightness)
		{
			m_fShownBrightness = brightness;
			if (m_Light)
				m_Light.SetColor(Color.FromVector(m_vLightColor), m_fLightValue + Math.Log2(brightness));

			if (m_Tube)
				m_Tube.SetEmissiveMultiplier(Math.Max(Math.Round(m_fGlow * brightness), 1));
		}

		if (!m_Light)
			return;

		m_Light.SetOrigin(GetLightPosition());
		m_Light.Update();
	}

	//------------------------------------------------------------------------------------------------
	override protected void ModeSwitch(EGadgetMode mode, IEntity charOwner)
	{
		super.ModeSwitch(mode, charOwner);

		if (mode == EGadgetMode.IN_HAND)
		{
			m_fSwing = -1;
			StartPose();
		}

		StartLook();
	}

	//------------------------------------------------------------------------------------------------
	//! Starts the arm movement of a throw
	void StartSwing()
	{
		m_fSwing = 0;
		m_bReleased = false;
	}

	//------------------------------------------------------------------------------------------------
	//! Call on the server
	//! \param[in] character who throws it
	//! \param[in] direction of the aim
	void Throw(notnull ChimeraCharacter character, vector direction)
	{
		InventoryItemComponent item = InventoryItemComponent.Cast(GetOwner().FindComponent(InventoryItemComponent));
		InventoryStorageManagerComponent inventory = character.GetCharacterController().GetInventoryStorageManager();
		if (!m_bCracked || !item || !item.GetParentSlot() || !inventory || direction.LengthSq() < 0.5)
			return;

		direction.Normalize();
		if (!inventory.TryRemoveItemFromStorage(GetOwner(), item.GetParentSlot().GetStorage()))
			return;

		vector start = GetThrowStart(character, direction);
		vector velocity = direction * THROW_SPEED + vector.Up * THROW_LIFT;
		Physics body = character.GetPhysics();
		if (body)
			velocity = velocity + body.GetVelocity();

		// The game lays it at the feet first
		GetGame().GetCallqueue().Call(Launch, start, velocity);
	}

	//------------------------------------------------------------------------------------------------
	//! \return point in front of the eyes, on this side of any wall
	protected vector GetThrowStart(notnull ChimeraCharacter character, vector direction)
	{
		vector eyes = character.EyePosition();
		array<IEntity> exclude = {character, GetOwner()};
		TraceParam trace = new TraceParam();
		trace.Start = eyes;
		trace.End = eyes + direction * (THROW_START + 0.1);
		trace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		trace.ExcludeArray = exclude;
		float free = character.GetWorld().TraceMove(trace, null);
		return eyes + direction * Math.Max(free * (THROW_START + 0.1) - 0.1, 0);
	}

	//------------------------------------------------------------------------------------------------
	//! On the server. The game does not replicate how a loose item moves, so every machine works out the flight
	//! and the server tells them in the end where it came to rest.
	protected void Launch(vector start, vector velocity)
	{
		if (GetOwner().GetParent())
			return;

		Fly(start, velocity);
		Rpc(RPC_DoFly, start, velocity);
		m_fFlight = 0;
		m_vFlightPoint = start;
		GetGame().GetCallqueue().Remove(CheckSettled);
		GetGame().GetCallqueue().CallLater(CheckSettled, SETTLE_INTERVAL, true);
	}

	//------------------------------------------------------------------------------------------------
	protected void CheckSettled()
	{
		m_fFlight += SETTLE_INTERVAL * 0.001;
		Physics body = GetOwner().GetPhysics();
		if (GetOwner().GetParent() || !body)
		{
			GetGame().GetCallqueue().Remove(CheckSettled);
			return;
		}

		CatchTunnelling(body);
		bool moves = body.GetVelocity().Length() > SETTLE_SPEED || body.GetAngularVelocity().Length() > SETTLE_TURN;
		if (m_fFlight < 0.5 || body.IsActive() && moves && m_fFlight < SETTLE_TIMEOUT)
			return;

		GetGame().GetCallqueue().Remove(CheckSettled);
		vector transform[4];
		GetOwner().GetWorldTransform(transform);
		transform[3] = GetRestPosition(transform);
		Settle(transform[3], transform[1], transform[0]);
		Rpc(RPC_DoSettle, transform[3], transform[1], transform[0]);
	}

	//------------------------------------------------------------------------------------------------
	//! Physics keeps a small gap below thin things, which shows on flat ground
	//! \return where it touches the surface it lies on, or its position when it leans on something
	protected vector GetRestPosition(vector transform[4])
	{
		vector mins, maxs;
		GetOwner().GetBounds(mins, maxs);
		array<IEntity> exclude = {GetOwner()};
		TraceParam trace = new TraceParam();
		trace.Start = transform[3];
		trace.End = transform[3] - vector.Up * LOWER_DISTANCE;
		trace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		trace.ExcludeArray = exclude;
		float free = GetOwner().GetWorld().TraceMove(trace, null);
		if (free >= 1 || ChimeraCharacter.Cast(trace.TraceEnt) || Math.AbsFloat(vector.Dot(trace.TraceNorm, transform[1])) > FLAT)
			return transform[3];

		return transform[3] - vector.Up * Math.Max(free * LOWER_DISTANCE - maxs[0], 0);
	}

	//------------------------------------------------------------------------------------------------
	//! Something this thin and fast can slip through a floor, so it is put back on the side it came from
	protected void CatchTunnelling(notnull Physics body)
	{
		vector position = GetOwner().GetOrigin();
		array<IEntity> exclude = {GetOwner()};
		TraceParam trace = new TraceParam();
		trace.Start = m_vFlightPoint;
		trace.End = position;
		trace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		trace.ExcludeArray = exclude;
		float free = GetOwner().GetWorld().TraceMove(trace, null);
		if (free < 1 && !ChimeraCharacter.Cast(trace.TraceEnt))
		{
			position = vector.Lerp(m_vFlightPoint, position, free) + trace.TraceNorm * CATCH_HEIGHT;
			vector transform[4];
			GetOwner().GetWorldTransform(transform);
			transform[3] = position;
			GetOwner().SetWorldTransform(transform);
			GetOwner().Update();
			vector velocity = body.GetVelocity();
			vector into = trace.TraceNorm * vector.Dot(velocity, trace.TraceNorm);
			body.SetVelocity((velocity - into) * 0.6 - into * 0.2);
		}

		m_vFlightPoint = position;
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	protected void RPC_DoFly(vector start, vector velocity)
	{
		FlyWhenLoose(start, velocity, 10);
	}

	//------------------------------------------------------------------------------------------------
	//! It may still be in the hand on this machine
	protected void FlyWhenLoose(vector start, vector velocity, int tries)
	{
		if (!GetOwner().GetParent())
			Fly(start, velocity);
		else if (tries > 0)
			GetGame().GetCallqueue().CallLater(FlyWhenLoose, 50, false, start, velocity, tries - 1);
	}

	//------------------------------------------------------------------------------------------------
	[RplRpc(RplChannel.Reliable, RplRcver.Broadcast)]
	protected void RPC_DoSettle(vector position, vector up, vector right)
	{
		Settle(position, up, right);
	}

	//------------------------------------------------------------------------------------------------
	protected void Settle(vector position, vector up, vector right)
	{
		if (GetOwner().GetParent())
			return;

		vector transform[4];
		BFL_ArmPose.MatrixFromYX(up, right, position, transform);
		GetOwner().SetWorldTransform(transform);
		GetOwner().Update();
		Physics body = GetOwner().GetPhysics();
		if (!body)
			return;

		body.SetVelocity(vector.Zero);
		body.SetAngularVelocity(vector.Zero);
		if (Math.AbsFloat(up[1]) < FLAT)
			body.SetActive(ActiveState.INACTIVE);
	}

	//------------------------------------------------------------------------------------------------
	protected void Fly(vector start, vector velocity)
	{
		Physics body = GetOwner().GetPhysics();
		if (!body)
			return;

		vector transform[4];
		GetOwner().GetWorldTransform(transform);
		transform[3] = start;
		GetOwner().SetWorldTransform(transform);
		GetOwner().Update();

		InventoryItemComponent item = InventoryItemComponent.Cast(GetOwner().FindComponent(InventoryItemComponent));
		if (item)
			item.EnablePhysics();

		body.SetActive(ActiveState.ACTIVE);
		body.SetVelocity(velocity);
		body.SetAngularVelocity(Vector(velocity[2], 0, -velocity[0]) * 1.1); // end over end
		StartLook();
	}

	//------------------------------------------------------------------------------------------------
	protected void StartPose()
	{
		// A dedicated server shows no arms
		if (!m_CharacterOwner || System.IsConsoleApp())
			return;

		if (!m_Pose || m_Pose.GetCharacter() != m_CharacterOwner)
		{
			StopPose();
			m_Pose = new BFL_ArmPose(m_CharacterOwner);
		}

		if (!m_Ticker)
		{
			m_Ticker = BFL_ChemlightTicker.Cast(GetGame().SpawnEntity(BFL_ChemlightTicker, GetOwner().GetWorld()));
			if (m_Ticker)
				m_Ticker.Start(this);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void StopPose()
	{
		if (m_Ticker)
			m_Ticker.Stop();

		m_Ticker = null;
		if (m_Pose)
			m_Pose.Reset();

		m_Pose = null;
		m_fWeight = 0;
		m_fSwing = -1;
	}

	//------------------------------------------------------------------------------------------------
	//! Every frame after the animation, for as long as the arm is posed
	void UpdateHold(float timeSlice)
	{
		if (!m_Pose || !m_Pose.GetCharacter())
		{
			StopPose();
			return;
		}

		ChimeraCharacter character = ChimeraCharacter.Cast(m_Pose.GetCharacter());
		CharacterControllerComponent controller = character.GetCharacterController();
		bool held = m_iMode == EGadgetMode.IN_HAND && m_CharacterOwner == character;
		UpdateSwing(character, controller, held, timeSlice);

		if (!m_Pose.IsValid())
		{
			if (!held)
				StopPose();

			return;
		}

		float goal;
		if ((held || m_fSwing >= 0) && !BFL_HandheldFlashlightComponent.IsLeftHandBusy(controller) && controller.GetLifeState() == ECharacterLifeState.ALIVE)
			goal = 1;

		if (m_fWeight < goal)
			m_fWeight = Math.Min(m_fWeight + timeSlice * BLEND_SPEED, goal);
		else
			m_fWeight = Math.Max(m_fWeight - timeSlice * BLEND_SPEED, goal);

		if (!held && m_fWeight <= 0)
		{
			StopPose();
			return;
		}

		UpdatePose(character, controller, held);
	}

	//------------------------------------------------------------------------------------------------
	//! \return direction the player aims in
	protected vector GetAim(notnull CharacterControllerComponent controller)
	{
		vector angles = controller.GetInputContext().GetAimingAngles() * Math.RAD2DEG;
		vector aim[4];
		Math3D.AnglesToMatrix(Vector(angles[0], angles[1], 0), aim);
		return aim[2];
	}

	//------------------------------------------------------------------------------------------------
	//! Only for the player who moves the arm, at the moment it leaves the hand
	protected void ReleaseSwing(notnull ChimeraCharacter character, vector direction)
	{
		SCR_GadgetManagerComponent.GetGadgetManager(character).BFL_AskThrowChemlight(this, direction);
	}

	//------------------------------------------------------------------------------------------------
	//! The player who throws decides when it leaves the hand
	protected void UpdateSwing(notnull ChimeraCharacter character, notnull CharacterControllerComponent controller, bool held, float timeSlice)
	{
		if (m_fSwing < 0)
			return;

		m_fSwing += timeSlice;
		if (!m_bReleased && m_fSwing >= SWING_RELEASE)
		{
			m_bReleased = true;
			if (held && character == SCR_PlayerController.GetLocalControlledEntity() && controller.GetLifeState() == ECharacterLifeState.ALIVE)
				ReleaseSwing(character, GetAim(controller));
		}

		if (m_fSwing >= SWING_TIME)
			m_fSwing = -1;
	}

	//------------------------------------------------------------------------------------------------
	//! \return middle of the grip from the head, along the aim
	protected vector GetGrip()
	{
		if (m_fSwing < 0)
			return m_vGrip;

		float back = SWING_RELEASE * 0.55;
		if (m_fSwing < back)
		{
			float share = m_fSwing / back;
			return vector.Lerp(m_vGrip, m_vSwingBack, share * share * (3 - 2 * share));
		}

		return vector.Lerp(m_vSwingBack, m_vSwingFront, Math.Min((m_fSwing - back) / (SWING_RELEASE - back), 1));
	}

	//------------------------------------------------------------------------------------------------
	protected void UpdatePose(notnull ChimeraCharacter character, notnull CharacterControllerComponent controller, bool held)
	{
		// Aim in character space
		vector world[4], aim[4], local[4];
		character.GetWorldTransform(world);
		vector angles = controller.GetInputContext().GetAimingAngles() * Math.RAD2DEG;
		Math3D.AnglesToMatrix(Vector(angles[0], angles[1] * AIM_SHARE, 0), aim);
		for (int i = 0; i < 3; i++)
		{
			local[i] = aim[i].InvMultiply3(world);
		}

		vector head[4], hand[4], item[4], itemWorld[4];
		Animation animation = character.GetAnimation();
		animation.GetBoneMatrix(animation.GetBoneIndex("Head"), head);
		// Thumb side towards the round end, the other way round than with a flashlight
		BFL_ArmPose.HandFromGrip(-m_vStick.Multiply3(local), m_vFingers.Multiply3(local), head[3] + GetGrip().Multiply3(local), hand);
		m_Pose.StraightenWrist(hand, m_vElbow.Multiply3(local));
		m_Pose.Apply(hand, m_vElbow.Multiply3(local), m_fWeight * m_fWeight * (3 - 2 * m_fWeight), true);
		if (!held)
			return;

		BFL_ArmPose.ItemFromHand(hand, m_fGripOffset, item);
		item[0] = -item[0];
		item[1] = -item[1];
		Math3D.MatrixMultiply4(world, item, itemWorld);
		GetOwner().SetWorldTransform(itemWorld);
		GetOwner().Update();
	}

	//------------------------------------------------------------------------------------------------
	//! \return how long a dropped stick may lie around before the game cleans it up
	float GetLitterTime(float lifetime)
	{
		return Math.Max(lifetime, Math.Min(GetTimeLeft(), MAX_LITTER_TIME));
	}

	//------------------------------------------------------------------------------------------------
	override bool RplSave(ScriptBitWriter writer)
	{
		if (!super.RplSave(writer))
			return false;

		// Where it was thrown to
		vector transform[4];
		GetOwner().GetWorldTransform(transform);
		writer.WriteBool(m_iMode == EGadgetMode.ON_GROUND);
		writer.WriteVector(transform[3]);
		writer.WriteVector(transform[1]);
		writer.WriteVector(transform[0]);
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override bool RplLoad(ScriptBitReader reader)
	{
		if (!super.RplLoad(reader))
			return false;

		bool loose;
		vector position, up, right;
		reader.ReadBool(loose);
		reader.ReadVector(position);
		reader.ReadVector(up);
		reader.ReadVector(right);
		if (loose)
			Settle(position, up, right);

		StartLook();
		return true;
	}

	//------------------------------------------------------------------------------------------------
	override void EOnInit(IEntity owner)
	{
		m_Tube = ParametricMaterialInstanceComponent.Cast(owner.FindComponent(ParametricMaterialInstanceComponent));
		IEntity child = owner.GetChildren();
		while (child && !m_Light)
		{
			m_Light = LightEntity.Cast(child);
			child = child.GetSibling();
		}
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		StopPose();
		if (GetGame() && GetGame().GetCallqueue())
		{
			GetGame().GetCallqueue().Remove(UpdateLook);
			GetGame().GetCallqueue().Remove(Launch);
			GetGame().GetCallqueue().Remove(CheckSettled);
			GetGame().GetCallqueue().Remove(FlyWhenLoose);
		}

		super.OnDelete(owner);
	}
}

class BFL_ChemlightTickerClass : GenericEntityClass
{
}

//! Exists only on this machine while a chemlight is held. On a client the game sends neither chemlights nor
//! the characters of other players any frame events, a local entity always gets them.
class BFL_ChemlightTicker : GenericEntity
{
	protected BFL_ChemlightComponent m_Chemlight;

	//------------------------------------------------------------------------------------------------
	void Start(notnull BFL_ChemlightComponent chemlight)
	{
		m_Chemlight = chemlight;
		SetEventMask(EntityEvent.POSTFRAME);
		SetFlags(EntityFlags.ACTIVE, false);
	}

	//------------------------------------------------------------------------------------------------
	void Stop()
	{
		m_Chemlight = null;
		ClearEventMask(EntityEvent.POSTFRAME);
		// Gone when the game is closing, the world then deletes this too
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().Call(SCR_EntityHelper.DeleteEntityAndChildren, this);
	}

	//------------------------------------------------------------------------------------------------
	override void EOnPostFrame(IEntity owner, float timeSlice)
	{
		if (m_Chemlight)
			m_Chemlight.UpdateHold(timeSlice);
	}
}

//! A chemlight that still shines marks something, so it stays longer than other litter
modded class SCR_GarbageSystem
{
	//------------------------------------------------------------------------------------------------
	override protected float OnInsertRequested(IEntity entity, float lifetime)
	{
		lifetime = super.OnInsertRequested(entity, lifetime);
		BFL_ChemlightComponent chemlight = BFL_ChemlightComponent.Cast(entity.FindComponent(BFL_ChemlightComponent));
		if (chemlight)
			return chemlight.GetLitterTime(lifetime);

		return lifetime;
	}
}
