[ComponentEditorProps(category: "GameScripted/BFL", description: "Marks a crewed searchlight and switches its light")]
class BFL_SearchlightComponentClass : ScriptComponentClass
{
}

//! Crewed searchlight. Turning, tilting and replicating the light are done by the turret and light components of the game.
class BFL_SearchlightComponent : ScriptComponent
{
	// The operator's animation graph can only be reached through variables that the character's graph has as well.
	// These belong to helicopter controls and are free behind a searchlight.
	protected static const string VAR_STEP_SPEED = "CyclicForward";
	protected static const string VAR_GROUND_LEFT = "CyclicAside";
	protected static const string VAR_GROUND_RIGHT = "AntiTorque";
	protected static const float MAX_STEP_SPEED = 3;

	protected static const float FOOT_SPACING = 0.115;
	protected static const float MAX_STEP_UP = 0.3;
	protected static const float MAX_STEP_DOWN = 0.4;

	// The engine fades a light out when its radius plus its distance to the camera is between about 450 m and 500 m.
	// So every machine shortens the lamp's light to what its own camera can get, and lights the rest of the beam
	// with a second light that starts further along the beam.
	protected static const float MAX_LIGHT_REACH = 450;
	protected static const float MIN_LIGHT_RADIUS = 30;
	protected static const float MIN_FAR_RADIUS = 60;
	protected static const float FAR_STEP = 10;
	protected static const float BLOCKED_CHECK_INTERVAL = 0.25;
	protected static const int IN_USE_CHECK_INTERVAL = 250; // ms

	[Attribute("360", UIWidgets.EditBox, "Length of the beam in metres")]
	protected float m_fRange;

	[Attribute("14.05", UIWidgets.EditBox, "LV of the lamp's light, used to match the second light")]
	protected float m_fLightValue;

	[Attribute("72", UIWidgets.EditBox, "Cone angle of the lamp's light, used to match the second light")]
	protected float m_fConeAngle;

	[Attribute("", UIWidgets.ResourceNamePicker, "Light for the far part of the beam", "et")]
	protected ResourceName m_sFarLight;

	protected LightEntity m_Light;
	protected LightEntity m_FarLight;
	protected float m_fLightRadius;
	protected float m_fFarStart = -1;
	protected float m_fFarRadius;
	protected float m_fBlockedCheck;
	protected bool m_bFarBlocked;

	protected BaseLightManagerComponent m_LightManager;
	protected BaseCompartmentSlot m_Compartment;
	protected ChimeraCharacter m_Operator;
	protected vector m_vOperatorPos;
	protected float m_fStepSpeed;
	protected float m_fGroundL;
	protected float m_fGroundR;
	protected bool m_bUpdating;

	//------------------------------------------------------------------------------------------------
	bool IsLit()
	{
		return m_LightManager && m_LightManager.GetLightsState(ELightType.SearchLight);
	}

	//------------------------------------------------------------------------------------------------
	//! Call on the server
	void Toggle()
	{
		if (m_LightManager)
			m_LightManager.SetLightsState(ELightType.SearchLight, !IsLit());
	}

	//------------------------------------------------------------------------------------------------
	//! \return searchlight the character is operating, if any
	static BFL_SearchlightComponent GetOperatedBy(IEntity user)
	{
		ChimeraCharacter character = ChimeraCharacter.Cast(user);
		if (!character)
			return null;

		CompartmentAccessComponent access = character.GetCompartmentAccessComponent();
		if (!access || !access.IsInCompartment())
			return null;

		BaseCompartmentSlot compartment = access.GetCompartment();
		if (!compartment)
			return null;

		return BFL_SearchlightComponent.Cast(compartment.GetOwner().FindComponent(BFL_SearchlightComponent));
	}

	//------------------------------------------------------------------------------------------------
	//! \return how far the ground under a foot is above (or below) the feet of the operator, in metres
	protected float GetGroundOffset(IEntity owner, vector operatorMat[4], float side)
	{
		vector foot = operatorMat[3] + operatorMat[0] * side;
		array<IEntity> exclude = {owner, m_Operator};

		TraceParam trace = new TraceParam();
		trace.Start = foot + operatorMat[1] * (MAX_STEP_UP + 0.3);
		trace.End = foot - operatorMat[1] * MAX_STEP_DOWN;
		trace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		trace.LayerMask = EPhysicsLayerPresets.Projectile;
		trace.ExcludeArray = exclude;

		float part = owner.GetWorld().TraceMove(trace, null);
		if (part >= 1)
			return 0;

		return Math.Min(MAX_STEP_UP + 0.3 - part * (MAX_STEP_UP + 0.3 + MAX_STEP_DOWN), MAX_STEP_UP);
	}

	//------------------------------------------------------------------------------------------------
	//! The operator is carried around the tripod by the seat; this makes the legs walk along and keeps both feet on uneven ground
	protected void UpdateOperator(IEntity owner, float timeSlice)
	{
		vector mat[4];
		m_Operator.GetWorldTransform(mat);

		// Speed to the side, positive to the right
		float speed = vector.Dot(mat[3] - m_vOperatorPos, mat[0]) / Math.Max(timeSlice, 0.001);
		m_vOperatorPos = mat[3];

		float blend = Math.Min(timeSlice * 10, 1);
		m_fStepSpeed = Math.Lerp(m_fStepSpeed, Math.Clamp(speed, -MAX_STEP_SPEED, MAX_STEP_SPEED), blend);
		m_fGroundL = Math.Lerp(m_fGroundL, GetGroundOffset(owner, mat, -FOOT_SPACING), blend);
		m_fGroundR = Math.Lerp(m_fGroundR, GetGroundOffset(owner, mat, FOOT_SPACING), blend);

		SetOperatorVariables(m_fStepSpeed / MAX_STEP_SPEED, m_fGroundL, m_fGroundR);
	}

	//------------------------------------------------------------------------------------------------
	protected void SetOperatorVariables(float stepSpeed, float groundL, float groundR)
	{
		CharacterAnimationComponent animation = m_Operator.GetAnimationComponent();
		if (!animation)
			return;

		SetOperatorVariable(animation, VAR_STEP_SPEED, stepSpeed);
		SetOperatorVariable(animation, VAR_GROUND_LEFT, groundL);
		SetOperatorVariable(animation, VAR_GROUND_RIGHT, groundR);
	}

	//------------------------------------------------------------------------------------------------
	protected void SetOperatorVariable(notnull CharacterAnimationComponent animation, string name, float value)
	{
		TAnimGraphVariable id = animation.BindVariableFloat(name);
		if (id >= 0)
			animation.SetSharedVariableFloat(id, value, true);
	}

	//------------------------------------------------------------------------------------------------
	protected LightEntity FindLight(IEntity owner)
	{
		IEntity child = owner.GetChildren();
		while (child)
		{
			LightEntity light = LightEntity.Cast(child);
			if (light)
				return light;

			child = child.GetSibling();
		}

		return null;
	}

	//------------------------------------------------------------------------------------------------
	//! People do not count, they only cover a small part of the beam
	protected bool FilterBlocking(notnull IEntity entity)
	{
		return !ChimeraCharacter.Cast(entity);
	}

	//------------------------------------------------------------------------------------------------
	protected bool IsBeamBlocked(IEntity owner, vector from, vector to)
	{
		array<IEntity> exclude = {owner};
		TraceParam trace = new TraceParam();
		trace.Start = from;
		trace.End = to;
		trace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		trace.LayerMask = EPhysicsLayerPresets.Projectile;
		trace.ExcludeArray = exclude;
		return owner.GetWorld().TraceMove(trace, FilterBlocking) < 1;
	}

	//------------------------------------------------------------------------------------------------
	protected void HideFarLight()
	{
		m_fFarStart = -1;
		m_fBlockedCheck = 0;
		if (m_FarLight && m_FarLight.IsEnabled())
			m_FarLight.SetEnabled(false);
	}

	//------------------------------------------------------------------------------------------------
	//! Fits the beam to the camera of this machine
	protected void UpdateBeam(IEntity owner, float timeSlice)
	{
		if (!m_Light)
			m_Light = FindLight(owner);

		if (!m_Light || !IsLit())
		{
			HideFarLight();
			return;
		}

		vector lamp[4], camera[4];
		m_Light.GetWorldTransform(lamp);
		owner.GetWorld().GetCurrentCamera(camera);

		float radius = Math.Clamp(MAX_LIGHT_REACH - vector.Distance(camera[3], lamp[3]), MIN_LIGHT_RADIUS, Math.Min(m_fRange, MAX_LIGHT_REACH));
		if (Math.AbsFloat(radius - m_fLightRadius) > 2)
		{
			m_fLightRadius = radius;
			m_Light.SetRadius(radius);
		}

		// Close to the lamp its own light reaches the end of the beam
		if (radius > Math.Min(m_fRange, MAX_LIGHT_REACH - 40) - 10)
		{
			HideFarLight();
			return;
		}

		// First start point from which the far light reaches the end of the beam and is still drawn for this camera
		float first = radius * 0.7;
		float start = first;
		while (start < m_fRange - MIN_FAR_RADIUS && vector.Distance(camera[3], lamp[3] + lamp[2] * start) + m_fRange - start > MAX_LIGHT_REACH)
		{
			start += FAR_STEP;
		}

		float farRadius = m_fRange - start;
		if (farRadius <= MIN_FAR_RADIUS)
		{
			start = first;
			farRadius = MAX_LIGHT_REACH - vector.Distance(camera[3], lamp[3] + lamp[2] * start);
		}

		if (farRadius < MIN_FAR_RADIUS)
		{
			HideFarLight();
			return;
		}

		m_fBlockedCheck -= timeSlice;
		if (m_fBlockedCheck <= 0)
		{
			m_fBlockedCheck = BLOCKED_CHECK_INTERVAL;
			m_bFarBlocked = IsBeamBlocked(owner, lamp[3] + lamp[2] * 0.3, lamp[3] + lamp[2] * start);
		}

		if (m_bFarBlocked)
		{
			if (m_FarLight && m_FarLight.IsEnabled())
				m_FarLight.SetEnabled(false);

			return;
		}

		vector mat[4] = lamp;
		mat[3] = lamp[3] + lamp[2] * start;
		if (!m_FarLight)
		{
			EntitySpawnParams params = new EntitySpawnParams();
			params.TransformMode = ETransformMode.WORLD;
			params.Transform = mat;
			m_FarLight = LightEntity.Cast(GetGame().SpawnEntityPrefabLocal(Resource.Load(m_sFarLight), owner.GetWorld(), params));
			if (!m_FarLight)
				return;
		}

		m_FarLight.SetWorldTransform(mat);
		if (Math.AbsFloat(start - m_fFarStart) > 2 || Math.AbsFloat(farRadius - m_fFarRadius) > 2)
		{
			// As wide and as bright as the real beam in the middle of the part it lights
			float middle = start + farRadius * 0.5;
			float widening = middle / (farRadius * 0.5);
			m_FarLight.SetConeAngle(2 * Math.RAD2DEG * Math.Atan2(Math.Tan(m_fConeAngle * 0.5 * Math.DEG2RAD) * widening, 1));
			m_FarLight.SetRadius(farRadius);
			m_FarLight.SetColor(new Color(1, 0.955, 0.87, 1), m_fLightValue - Math.Log2(middle));
			m_fFarStart = start;
			m_fFarRadius = farRadius;
		}

		if (!m_FarLight.IsEnabled())
			m_FarLight.SetEnabled(true);
	}

	//------------------------------------------------------------------------------------------------
	//! Starts the updates of every frame once somebody operates the searchlight or it shines. The frame event cannot be used
	//! for this: the engine does not send it to the machines of players who watch somebody else's searchlight.
	protected void CheckInUse()
	{
		if (m_bUpdating || (!IsLit() && !m_Compartment.GetOccupant()))
			return;

		m_bUpdating = true;
		GetGame().GetCallqueue().CallLater(UpdateLooks, 0, true);
	}

	//------------------------------------------------------------------------------------------------
	//! Runs every frame while the searchlight is in use
	protected void UpdateLooks()
	{
		IEntity owner = GetOwner();
		float timeSlice = owner.GetWorld().GetTimeSlice();
		ChimeraCharacter occupant;
		if (m_Compartment)
			occupant = ChimeraCharacter.Cast(m_Compartment.GetOccupant());

		if (occupant != m_Operator)
		{
			if (m_Operator)
				SetOperatorVariables(0, 0, 0);

			m_Operator = occupant;
			m_fStepSpeed = 0;
			m_fGroundL = 0;
			m_fGroundR = 0;
			if (m_Operator)
				m_vOperatorPos = m_Operator.GetOrigin();
		}

		if (m_Operator)
			UpdateOperator(owner, timeSlice);

		UpdateBeam(owner, timeSlice);

		if (!m_Operator && !IsLit())
		{
			m_bUpdating = false;
			GetGame().GetCallqueue().Remove(UpdateLooks);
		}
	}

	//------------------------------------------------------------------------------------------------
	override void OnDelete(IEntity owner)
	{
		if (GetGame() && GetGame().GetCallqueue())
		{
			GetGame().GetCallqueue().Remove(CheckInUse);
			GetGame().GetCallqueue().Remove(UpdateLooks);
		}

		if (m_FarLight)
			delete m_FarLight;

		super.OnDelete(owner);
	}

	//------------------------------------------------------------------------------------------------
	override void EOnInit(IEntity owner)
	{
		m_LightManager = BaseLightManagerComponent.Cast(owner.FindComponent(BaseLightManagerComponent));

		BaseCompartmentManagerComponent compartments = BaseCompartmentManagerComponent.Cast(owner.FindComponent(BaseCompartmentManagerComponent));
		if (!compartments)
			return;

		array<BaseCompartmentSlot> slots = {};
		compartments.GetCompartments(slots);
		if (slots.IsEmpty())
			return;

		m_Compartment = slots[0];

		// Only for the looks, so a dedicated server does not need it
		if (!System.IsConsoleApp() && GetGame().InPlayMode())
			GetGame().GetCallqueue().CallLater(CheckInUse, IN_USE_CHECK_INTERVAL, true);
	}

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		SetEventMask(owner, EntityEvent.INIT);
	}
}
