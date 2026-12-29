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

	protected BaseLightManagerComponent m_LightManager;
	protected BaseCompartmentSlot m_Compartment;
	protected ChimeraCharacter m_Operator;
	protected vector m_vOperatorPos;
	protected float m_fStepSpeed;
	protected float m_fGroundL;
	protected float m_fGroundR;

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
	override void EOnFrame(IEntity owner, float timeSlice)
	{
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
		if (!System.IsConsoleApp())
			SetEventMask(owner, EntityEvent.FRAME);
	}

	//------------------------------------------------------------------------------------------------
	override void OnPostInit(IEntity owner)
	{
		super.OnPostInit(owner);
		SetEventMask(owner, EntityEvent.INIT);
	}
}
