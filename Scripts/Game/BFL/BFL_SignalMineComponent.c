[EntityEditorProps(category: "GameScripted/Gadgets", description: "Signal mine that is set up with a wire, whistles and then shoots coloured stars into the air", color: "0 0 255 255")]
class BFL_SignalMineComponentClass : BFL_TripFlareComponentClass
{
}

//! Soviet SM signal mine. Set up like the trip flare. When it goes off it throws off its fuze, whistles, then shoots one star after another.
//! Every machine works out the stars from the time it went off and the place it stands at, so they need no network traffic.
class BFL_SignalMineComponent : BFL_TripFlareComponent
{
	protected static const float MINE_GRIP_HEIGHT = 0.109; // m, 3 cm of it are in the ground
	protected static const float MINE_WALL_GAP = 0.0165; // m
	protected static const float MINE_CRAWL_HEIGHT = 0.28; // m, the wire is lower at the mine
	protected static const vector MINE_HOOK = "0 0.191 0.0287"; // ring of the pin
	protected static const float WHISTLE_END = 9; // s after it went off
	protected static const float STARS_START = 9.6; // s
	protected static const float STAR_INTERVAL = 0.85; // s
	protected static const int STARS = 13;
	protected static const float LATE_STAR = 0.4; // s, a star is left out when this machine is later than that
	protected static const float STAR_SPEED = 17; // m/s, about 13 m high
	protected static const float STAR_SPEED_SPREAD = 2.5; // m/s
	protected static const float STAR_TILT = 0.09; // sideways share of the speed
	protected static const float DARK = 0.001; // the light of the tube between two stars

	protected static const ResourceName MINE_MODEL = "{AC884DF072B86111}Assets/Items/Equipment/Flares/BFL_SignalMine.xob";
	protected static const ResourceName MINE_WALL_MODEL = "{0D941E815E2F45A0}Assets/Items/Equipment/Flares/BFL_SignalMine_Wall.xob";
	protected static const ResourceName FIRED_MODEL = "{B4CC35002148219D}Assets/Items/Equipment/Flares/BFL_SignalMine_Fired.xob";
	protected static const ResourceName FIRED_WALL_MODEL = "{6B5ED29F7C00D72B}Assets/Items/Equipment/Flares/BFL_SignalMine_FiredWall.xob";

	[Attribute("", UIWidgets.ResourceNamePicker, desc: "Flash and smoke when it goes off and with each star", params: "ptc", category: "Flare")]
	protected ResourceName m_sPopEffect;

	[Attribute("", UIWidgets.Object, desc: "Kinds of stars, shot in turn", category: "Flare")]
	protected ref array<ref BFL_SignalStarKind> m_aStars;

	protected int m_iNextStar;
	protected float m_fLastPop = -1; // age at the last flash

	//------------------------------------------------------------------------------------------------
	override protected ResourceName GetSetModel(bool wall)
	{
		if (wall)
			return MINE_WALL_MODEL;

		return MINE_MODEL;
	}

	//------------------------------------------------------------------------------------------------
	override protected ResourceName GetLitModel()
	{
		if (!m_bLitLook)
			return GetSetModel(m_bWallModel);

		if (m_bWallModel)
			return FIRED_WALL_MODEL;

		return FIRED_MODEL;
	}

	//------------------------------------------------------------------------------------------------
	override protected vector GetHook()
	{
		return MINE_HOOK;
	}

	//------------------------------------------------------------------------------------------------
	override protected float GetGripHeight()
	{
		return MINE_GRIP_HEIGHT;
	}

	//------------------------------------------------------------------------------------------------
	override protected float GetWallGap()
	{
		return MINE_WALL_GAP;
	}

	//------------------------------------------------------------------------------------------------
	override protected float GetCrawlHeight()
	{
		return MINE_CRAWL_HEIGHT;
	}

	//------------------------------------------------------------------------------------------------
	//! The light at the tube is small, no need to change its reach
	override protected void UpdateRadius()
	{
	}

	//------------------------------------------------------------------------------------------------
	//! Sparks while it whistles, then a flash with each star
	override protected float GetFlicker()
	{
		float age = GetAge();
		float share = DARK;
		if (age < WHISTLE_END)
			share = 0.25 + Math.RandomFloat(-0.08, 0.08);

		if (m_fLastPop >= 0)
			share = Math.Max(share, Math.Pow(Math.E, (m_fLastPop - age) * 9));

		return share;
	}

	//------------------------------------------------------------------------------------------------
	override protected void ShowLit()
	{
		super.ShowLit();
		if (GetAge() < FRESH_TIME && IsBurning())
			ShowPop();
	}

	//------------------------------------------------------------------------------------------------
	override protected void StartEffect()
	{
		if (GetAge() < WHISTLE_END)
		{
			super.StartEffect();
			return;
		}

		StopEffect();
		ShootStars();
	}

	//------------------------------------------------------------------------------------------------
	protected void ShowPop()
	{
		m_fLastPop = GetAge();
		if (m_sPopEffect.IsEmpty())
			return;

		ParticleEffectEntitySpawnParams params = new ParticleEffectEntitySpawnParams();
		params.TargetWorld = GetOwner().GetWorld();
		params.Parent = GetOwner();
		params.Transform[3] = m_vFlame;
		params.UseFrameEvent = true;
		ParticleEffectEntity.SpawnParticleEffect(m_sPopEffect, params);
	}

	//------------------------------------------------------------------------------------------------
	//! Shoots every star that is due
	protected void ShootStars()
	{
		if (!m_aStars || m_aStars.IsEmpty())
			return;

		while (m_iNextStar < STARS)
		{
			float late = GetAge() - STARS_START - m_iNextStar * STAR_INTERVAL;
			if (late < 0)
				return;

			if (late < LATE_STAR)
				ShootStar(m_iNextStar);

			m_iNextStar++;
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void ShootStar(int index)
	{
		// The same on every machine
		RandomGenerator random = new RandomGenerator();
		random.SetSeed(index * 7919 + Math.Round(Math.AbsFloat(m_vSpot[0]) * 10) + Math.Round(Math.AbsFloat(m_vSpot[2]) * 10) * 31);
		vector direction = Vector(random.RandFloatXY(-STAR_TILT, STAR_TILT), 1, random.RandFloatXY(-STAR_TILT, STAR_TILT));
		vector velocity = GetOwner().VectorToParent(direction) * (STAR_SPEED + random.RandFloatXY(-STAR_SPEED_SPREAD, STAR_SPEED_SPREAD));

		BFL_SignalStar star = BFL_SignalStar.Cast(GetGame().SpawnEntity(BFL_SignalStar, GetOwner().GetWorld()));
		if (star)
			star.Start(GetOwner(), GetFlamePosition(), velocity, m_aStars[index % m_aStars.Count()]);

		ShowPop();
		SoundComponent sound = SoundComponent.Cast(GetOwner().FindComponent(SoundComponent));
		if (sound)
			sound.SoundEvent(m_sIgniteSound);
	}
}

[BaseContainerProps()]
class BFL_SignalStarKind
{
	[Attribute("1 0.15 0.11", UIWidgets.Coords, desc: "Color of the light it casts")]
	vector m_vColor;

	[Attribute("8", UIWidgets.EditBox, desc: "Light value")]
	float m_fLightValue;

	[Attribute("70", UIWidgets.EditBox, desc: "How far it lights up the surroundings\n[m]")]
	float m_fRadius;

	[Attribute("3", UIWidgets.EditBox, desc: "How long it burns\n[s]")]
	float m_fBurnTime;

	[Attribute("", UIWidgets.ResourceNamePicker, desc: "Star with its trail", params: "ptc")]
	ResourceName m_sEffect;
}

class BFL_SignalStarClass : GenericEntityClass
{
}

//! Burning star in the air, only on this machine
class BFL_SignalStar : GenericEntity
{
	protected static const float GRAVITY = 9.81; // m/s2
	protected static const float DRAG = 0.06; // 1/s
	protected static const float BOUNCE = 0.3;
	protected static const float LONGEST_STEP = 0.1; // s
	protected static const float CATCH_TIME = 0.08; // s
	protected static const float FADE_TIME = 0.35; // s
	protected static const float SURFACE_GAP = 0.05; // m
	protected static const float LIGHT_LIFT = 0.15; // m, so that ground it lies on is lit
	protected static const float TRAIL_TIME = 4; // s, until the smoke is gone

	protected vector m_vVelocity;
	protected float m_fAge;
	protected ref BFL_SignalStarKind m_Kind;
	protected IEntity m_Mine;
	protected LightEntity m_Light;
	protected ParticleEffectEntity m_Effect;

	//------------------------------------------------------------------------------------------------
	void Start(notnull IEntity mine, vector position, vector velocity, notnull BFL_SignalStarKind kind)
	{
		m_Mine = mine;
		m_vVelocity = velocity;
		m_Kind = kind;
		SetOrigin(position);
		m_Light = LightEntity.CreateLight(LightType.POINT, 0, kind.m_fRadius, Color.FromVector(kind.m_vColor), kind.m_fLightValue - 4, position);

		ParticleEffectEntitySpawnParams params = new ParticleEffectEntitySpawnParams();
		params.TargetWorld = GetWorld();
		params.Parent = this;
		params.UseFrameEvent = true;
		m_Effect = ParticleEffectEntity.SpawnParticleEffect(kind.m_sEffect, params);

		SetEventMask(EntityEvent.FRAME);
		SetFlags(EntityFlags.ACTIVE, false);
	}

	//------------------------------------------------------------------------------------------------
	override void EOnFrame(IEntity owner, float timeSlice)
	{
		m_fAge += timeSlice;
		if (m_fAge >= m_Kind.m_fBurnTime)
		{
			GoOut();
			return;
		}

		Move(Math.Min(timeSlice, LONGEST_STEP));
		if (!m_Light)
			return;

		float share = Math.Min(m_fAge / CATCH_TIME, (m_Kind.m_fBurnTime - m_fAge) / FADE_TIME);
		share = Math.Clamp(share, 0.02, 1) * Math.RandomFloat(0.9, 1.1);
		m_Light.SetColor(Color.FromVector(m_Kind.m_vColor), m_Kind.m_fLightValue + Math.Log2(share));
		m_Light.SetOrigin(GetOrigin() + vector.Up * LIGHT_LIFT);
		m_Light.Update();
	}

	//------------------------------------------------------------------------------------------------
	//! Stays below a roof and does not fall through the ground
	protected void Move(float time)
	{
		m_vVelocity = m_vVelocity * (1 - DRAG * time) - vector.Up * GRAVITY * time;
		vector from = GetOrigin();
		vector to = from + m_vVelocity * time;
		array<IEntity> exclude = {this, m_Mine};
		TraceParam trace = new TraceParam();
		trace.Start = from;
		trace.End = to;
		trace.Flags = TraceFlags.WORLD | TraceFlags.ENTS;
		trace.ExcludeArray = exclude;
		float free = GetWorld().TraceMove(trace, null);
		if (free < 1)
		{
			to = vector.Lerp(from, to, free) + trace.TraceNorm * SURFACE_GAP;
			vector into = trace.TraceNorm * vector.Dot(m_vVelocity, trace.TraceNorm);
			m_vVelocity = (m_vVelocity - into) * 0.6 - into * BOUNCE;
		}

		SetOrigin(to);
		Update();
	}

	//------------------------------------------------------------------------------------------------
	protected void GoOut()
	{
		ClearEventMask(EntityEvent.FRAME);
		if (m_Effect)
			m_Effect.StopEmission();

		RemoveLight();
		if (GetGame() && GetGame().GetCallqueue())
			GetGame().GetCallqueue().CallLater(SCR_EntityHelper.DeleteEntityAndChildren, TRAIL_TIME * 1000, false, this);
	}

	//------------------------------------------------------------------------------------------------
	protected void RemoveLight()
	{
		if (m_Light)
			SCR_EntityHelper.DeleteEntityAndChildren(m_Light);

		m_Light = null;
	}
}
