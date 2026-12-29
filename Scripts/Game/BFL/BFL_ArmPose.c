//! Places the left arm of a character so that the hand grips a flashlight at a wanted spot.
//! Works on top of the regular character animation, bone by bone, and only on this machine.
class BFL_ArmPose
{
	//! Flashlight inside the closed left hand, in hand bone space: middle of the grip and direction towards the lens
	static const vector GRIP_CENTER = "0.045 0.072 -0.059";
	static const vector GRIP_AXIS = "0.938 -0.203 -0.282";

	//! Share of the wrist twist handed over to the forearm bones, avoids a pinched wrist
	static const float FOREARM_TWIST = 0.4;

	//! How far the shoulder may follow a hand that is hard to reach, and the bend of the elbow it tries to keep
	static const float SHOULDER_MAX = 0.35; // rad
	static const float ELBOW_SLACK = 0.02; // m
	static const float ELBOW_LOCK = 0.005; // m

	protected IEntity m_Character;
	protected bool m_bBonesChanged;

	protected TNodeId m_iChest;
	protected TNodeId m_iShoulder;
	protected TNodeId m_iArm;
	protected TNodeId m_iArmTwist;
	protected TNodeId m_iForearm;
	protected TNodeId m_iForearmTwist;
	protected TNodeId m_iHand;

	protected ref array<TNodeId> m_aFingerBones = {};
	protected ref array<vector> m_aFingerX = {};
	protected ref array<vector> m_aFingerY = {};

	//------------------------------------------------------------------------------------------------
	static vector Cross(vector a, vector b)
	{
		return Vector(a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]);
	}

	//------------------------------------------------------------------------------------------------
	//! Rotates the axes of a matrix around a unit axis, position stays
	static void RotateAxes(inout vector mat[4], vector axis, float angle)
	{
		float s = Math.Sin(angle);
		float c = Math.Cos(angle);
		for (int i = 0; i < 3; i++)
		{
			vector v = mat[i];
			mat[i] = v * c + Cross(axis, v) * s + axis * (vector.Dot(axis, v) * (1 - c));
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Rotates the axes of a matrix by the shortest turn that brings one direction onto another
	static void SwingAxes(inout vector mat[4], vector from, vector to)
	{
		from.Normalize();
		to.Normalize();
		vector axis = Cross(from, to);
		float s = axis.Length();
		if (s < 0.0001)
			return;

		RotateAxes(mat, axis * (1 / s), Math.Atan2(s, vector.Dot(from, to)));
	}

	//------------------------------------------------------------------------------------------------
	//! Builds an orthonormal matrix whose second axis is exact and whose first axis is as close as possible
	static void MatrixFromYX(vector y, vector x, vector position, out vector mat[4])
	{
		y.Normalize();
		x = x - y * vector.Dot(x, y);
		x.Normalize();
		mat[0] = x;
		mat[1] = y;
		mat[2] = Cross(x, y);
		mat[3] = position;
	}

	//------------------------------------------------------------------------------------------------
	static void Blend(vector a[4], vector b[4], float weight, out vector result[4])
	{
		MatrixFromYX(vector.Lerp(a[1], b[1], weight), vector.Lerp(a[0], b[0], weight), vector.Lerp(a[3], b[3], weight), result);
	}

	//------------------------------------------------------------------------------------------------
	//! \param[in] lens direction the lens faces
	//! \param[in] fingers direction from the wrist to the knuckles, only its part across the lens direction is used
	//! \param[in] grip middle of the grip
	//! \param[out] hand hand bone matrix, in the space of the inputs
	static void HandFromGrip(vector lens, vector fingers, vector grip, out vector hand[4])
	{
		// Frame of the grip expressed in hand space, and the same frame where it should end up
		vector inHand[4], wanted[4], inverse[4];
		MatrixFromYX(GRIP_AXIS, "0 1 0", GRIP_CENTER, inHand);
		MatrixFromYX(lens, fingers, grip, wanted);
		Math3D.MatrixGetInverse4(inHand, inverse);
		Math3D.MatrixMultiply4(wanted, inverse, hand);
	}

	//------------------------------------------------------------------------------------------------
	//! \param[in] hand hand bone matrix
	//! \param[in] gripOffset where the hand grips the flashlight, from its origin towards the lens
	//! \param[out] item matrix of a flashlight whose lens faces along its Y axis
	static void ItemFromHand(vector hand[4], float gripOffset, out vector item[4])
	{
		vector inHand[4];
		MatrixFromYX(GRIP_AXIS, "0 1 0", GRIP_CENTER, inHand);
		Math3D.MatrixMultiply4(hand, inHand, item);
		item[3] = item[3] - item[1] * gripOffset;
	}

	//------------------------------------------------------------------------------------------------
	protected void ChildMatrix(vector parent[4], TNodeId bone, out vector result[4])
	{
		vector local[4];
		m_Character.GetAnimation().GetBoneLocalMatrix(bone, local);
		Math3D.MatrixMultiply4(parent, local, result);
	}

	//------------------------------------------------------------------------------------------------
	protected void SetBone(TNodeId bone, vector animated[4], vector wanted[4])
	{
		vector delta[4];
		Math3D.MatrixInvMultiply4(animated, wanted, delta);
		m_Character.GetAnimation().SetBoneMatrix(m_Character, bone, delta);
	}

	//------------------------------------------------------------------------------------------------
	//! Turns the shoulder towards a hand that the arm alone can barely reach
	//! \param[in] goal wanted wrist position
	//! \param[in] weight 0 is the regular animation
	//! \param[out] shoulder animated shoulder bone
	//! \param[out] wanted shoulder bone after the turn
	//! \return length of the stretched arm
	protected float TurnShoulder(vector goal, float weight, out vector shoulder[4], out vector wanted[4])
	{
		vector chest[4], arm[4], armTwist[4], forearm[4], forearmTwist[4], hand[4];
		m_Character.GetAnimation().GetBoneMatrix(m_iChest, chest);
		ChildMatrix(chest, m_iShoulder, shoulder);
		Math3D.MatrixCopy(shoulder, wanted);
		ChildMatrix(shoulder, m_iArm, arm);
		ChildMatrix(arm, m_iArmTwist, armTwist);
		ChildMatrix(armTwist, m_iForearm, forearm);
		ChildMatrix(forearm, m_iForearmTwist, forearmTwist);
		ChildMatrix(forearmTwist, m_iHand, hand);
		float length = vector.Distance(arm[3], forearm[3]) + vector.Distance(forearm[3], hand[3]);

		vector reach = goal - arm[3];
		float missing = reach.Length() - (length - ELBOW_SLACK);
		if (missing <= 0)
			return length;

		reach.Normalize();
		vector axis = Cross(arm[3] - shoulder[3], reach);
		float leverage = axis.Length(); // travel towards the goal per radian
		if (leverage < 0.01)
			return length;

		RotateAxes(wanted, axis * (1 / leverage), Math.Min(missing / leverage, SHOULDER_MAX) * weight);
		return length;
	}

	//------------------------------------------------------------------------------------------------
	//! \param[in] hand wanted hand matrix
	//! \param[in] direction unit direction the hand may give way to
	//! \return how far the hand has to move that way until the arm reaches it
	float GetMissingReach(vector hand[4], vector direction)
	{
		vector shoulder[4], wanted[4], arm[4];
		float length = TurnShoulder(hand[3], 1, shoulder, wanted) - ELBOW_LOCK;
		ChildMatrix(wanted, m_iArm, arm);
		vector reach = hand[3] - arm[3];
		float excess = vector.Dot(reach, reach) - length * length;
		if (excess <= 0)
			return 0;

		float along = -vector.Dot(reach, direction);
		return along - Math.Sqrt(Math.Max(0, along * along - excess));
	}

	//------------------------------------------------------------------------------------------------
	//! Turns the hand in line with the forearm so that the wrist stays unbent, the grip stays where it is
	//! \param[inout] hand wanted hand matrix in character space
	//! \param[in] elbow direction the elbow should point to, in character space
	void StraightenWrist(inout vector hand[4], vector elbow)
	{
		vector chest[4], shoulder[4], arm[4], armTwist[4], forearm[4], forearmTwist[4], animatedHand[4];
		m_Character.GetAnimation().GetBoneMatrix(m_iChest, chest);
		ChildMatrix(chest, m_iShoulder, shoulder);
		ChildMatrix(shoulder, m_iArm, arm);
		ChildMatrix(arm, m_iArmTwist, armTwist);
		ChildMatrix(armTwist, m_iForearm, forearm);
		ChildMatrix(forearm, m_iForearmTwist, forearmTwist);
		ChildMatrix(forearmTwist, m_iHand, animatedHand);
		float upper = vector.Distance(arm[3], forearm[3]);
		float lower = vector.Distance(forearm[3], animatedHand[3]);
		vector grip = GRIP_CENTER.Multiply4(hand);

		// Turning the hand moves the wrist, which moves the elbow again
		for (int i = 0; i < 4; i++)
		{
			vector reach = hand[3] - arm[3];
			float distance = Math.Clamp(reach.Length(), 0.1, upper + lower - ELBOW_LOCK);
			reach.Normalize();
			vector pole = elbow - reach * vector.Dot(elbow, reach);
			pole.Normalize();
			float cosine = Math.Clamp((upper * upper + distance * distance - lower * lower) / (2 * upper * distance), -1, 1);
			vector bend = arm[3] + reach * (upper * cosine) + pole * (upper * Math.Sqrt(1 - cosine * cosine));
			SwingAxes(hand, hand[1], hand[3] - bend);
			hand[3] = hand[3] + grip - GRIP_CENTER.Multiply4(hand);
		}
	}

	//------------------------------------------------------------------------------------------------
	//! Moves the arm for this frame.
	//! \param[inout] hand wanted hand matrix in character space, returns the matrix that was really reached
	//! \param[in] elbow direction the elbow should point to, in character space
	//! \param[in] weight 0 is the regular animation, 1 the wanted pose
	//! \param[in] closeFingers also wrap the fingers around the flashlight
	void Apply(inout vector hand[4], vector elbow, float weight, bool closeFingers)
	{
		vector chest[4], shoulder[4], wantedShoulder[4], arm[4], armTwist[4], forearm[4], forearmTwist[4], animatedHand[4];
		m_Character.GetAnimation().GetBoneMatrix(m_iChest, chest);
		ChildMatrix(chest, m_iShoulder, shoulder);
		ChildMatrix(shoulder, m_iArm, arm);
		ChildMatrix(arm, m_iArmTwist, armTwist);
		ChildMatrix(armTwist, m_iForearm, forearm);
		ChildMatrix(forearm, m_iForearmTwist, forearmTwist);
		ChildMatrix(forearmTwist, m_iHand, animatedHand);

		vector goal[4];
		Blend(animatedHand, hand, weight, goal);

		// Shoulder
		TurnShoulder(goal[3], weight, shoulder, wantedShoulder);
		SetBone(m_iShoulder, shoulder, wantedShoulder);
		ChildMatrix(wantedShoulder, m_iArm, arm);
		ChildMatrix(arm, m_iArmTwist, armTwist);
		ChildMatrix(armTwist, m_iForearm, forearm);
		ChildMatrix(forearm, m_iForearmTwist, forearmTwist);
		ChildMatrix(forearmTwist, m_iHand, animatedHand);

		// Elbow position from the triangle shoulder - elbow - wrist
		float upperLength = vector.Distance(arm[3], forearm[3]);
		float lowerLength = vector.Distance(forearm[3], animatedHand[3]);
		vector reach = goal[3] - arm[3];
		float distance = Math.Clamp(reach.Length(), 0.1, upperLength + lowerLength - ELBOW_LOCK);
		reach.Normalize();
		goal[3] = arm[3] + reach * distance;

		vector animatedElbow = forearm[3] - arm[3];
		vector pole = vector.Lerp(animatedElbow.Normalized(), elbow.Normalized(), weight);
		pole = pole - reach * vector.Dot(pole, reach);
		pole.Normalize();

		float cosine = (upperLength * upperLength + distance * distance - lowerLength * lowerLength) / (2 * upperLength * distance);
		cosine = Math.Clamp(cosine, -1, 1);
		vector elbowOffset = reach * (upperLength * cosine) + pole * (upperLength * Math.Sqrt(1 - cosine * cosine));

		// Upper arm
		vector wantedArm[4];
		Math3D.MatrixCopy(arm, wantedArm);
		SwingAxes(wantedArm, animatedElbow, elbowOffset);
		SetBone(m_iArm, arm, wantedArm);

		// Forearm
		vector wantedForearm[4], twistedHand[4];
		ChildMatrix(wantedArm, m_iArmTwist, armTwist);
		ChildMatrix(armTwist, m_iForearm, forearm);
		ChildMatrix(forearm, m_iForearmTwist, forearmTwist);
		ChildMatrix(forearmTwist, m_iHand, animatedHand);
		Math3D.MatrixCopy(forearm, wantedForearm);
		SwingAxes(wantedForearm, animatedHand[3] - forearm[3], goal[3] - forearm[3]);

		// Share the roll of the hand with the forearm
		ChildMatrix(wantedForearm, m_iForearmTwist, forearmTwist);
		ChildMatrix(forearmTwist, m_iHand, twistedHand);
		vector axis = goal[3] - forearm[3];
		axis.Normalize();
		vector from = twistedHand[0] - axis * vector.Dot(twistedHand[0], axis);
		vector to = goal[0] - axis * vector.Dot(goal[0], axis);
		float twist = Math.Atan2(vector.Dot(axis, Cross(from, to)), vector.Dot(from, to));
		RotateAxes(wantedForearm, axis, twist * FOREARM_TWIST);
		SetBone(m_iForearm, forearm, wantedForearm);

		vector wantedTwist[4];
		ChildMatrix(wantedForearm, m_iForearmTwist, forearmTwist);
		Math3D.MatrixCopy(forearmTwist, wantedTwist);
		RotateAxes(wantedTwist, axis, twist * FOREARM_TWIST);
		SetBone(m_iForearmTwist, forearmTwist, wantedTwist);

		// Hand
		ChildMatrix(wantedTwist, m_iHand, animatedHand);
		goal[3] = animatedHand[3];
		SetBone(m_iHand, animatedHand, goal);
		Math3D.MatrixCopy(goal, hand);

		if (closeFingers)
		{
			vector local[4], fist[4], finger[4];
			foreach (int i, TNodeId bone : m_aFingerBones)
			{
				m_Character.GetAnimation().GetBoneLocalMatrix(bone, local);
				MatrixFromYX(m_aFingerY[i], m_aFingerX[i], local[3], fist);
				Blend(local, fist, weight, finger);
				SetBone(bone, local, finger);
			}
		}

		m_bBonesChanged = true;
	}

	//------------------------------------------------------------------------------------------------
	//! Hands the arm back to the regular animation
	void Reset()
	{
		if (!m_bBonesChanged || !m_Character)
			return;

		m_bBonesChanged = false;
		vector identity[4];
		Math3D.MatrixIdentity4(identity);
		foreach (TNodeId bone : {m_iShoulder, m_iArm, m_iForearm, m_iForearmTwist, m_iHand})
		{
			m_Character.GetAnimation().SetBoneMatrix(m_Character, bone, identity);
		}

		foreach (TNodeId finger : m_aFingerBones)
		{
			m_Character.GetAnimation().SetBoneMatrix(m_Character, finger, identity);
		}
	}

	//------------------------------------------------------------------------------------------------
	protected void AddFinger(string bone, vector x, vector y)
	{
		TNodeId id = m_Character.GetAnimation().GetBoneIndex(bone);
		if (id == -1)
			return;

		m_aFingerBones.Insert(id);
		m_aFingerX.Insert(x);
		m_aFingerY.Insert(y);
	}

	//------------------------------------------------------------------------------------------------
	IEntity GetCharacter()
	{
		return m_Character;
	}

	//------------------------------------------------------------------------------------------------
	//! \return false when the character has a different skeleton
	bool IsValid()
	{
		return m_Character && m_Character.GetAnimation() && m_iChest != -1 && m_iShoulder != -1 && m_iArm != -1 && m_iArmTwist != -1 && m_iForearm != -1 && m_iForearmTwist != -1 && m_iHand != -1;
	}

	//------------------------------------------------------------------------------------------------
	void BFL_ArmPose(notnull IEntity character)
	{
		m_Character = character;
		if (!character.GetAnimation())
			return;

		m_iChest = m_Character.GetAnimation().GetBoneIndex("Spine5");
		m_iShoulder = m_Character.GetAnimation().GetBoneIndex("LeftShoulder");
		m_iArm = m_Character.GetAnimation().GetBoneIndex("LeftArm");
		m_iArmTwist = m_Character.GetAnimation().GetBoneIndex("LeftArmTwist");
		m_iForearm = m_Character.GetAnimation().GetBoneIndex("LeftForeArm");
		m_iForearmTwist = m_Character.GetAnimation().GetBoneIndex("LeftForeArmTwist");
		m_iHand = m_Character.GetAnimation().GetBoneIndex("LeftHand");

		// Fist around the flashlight
		AddFinger("LeftHandIndex1", "0.982 0.15 0.116", "-0.15 0.989 -0.011");
		AddFinger("LeftHandIndex2", "0.976 -0.112 -0.187", "-0.033 0.772 -0.634");
		AddFinger("LeftHandIndex3", "0.992 0.116 0.048", "0.029 0.162 -0.986");
		AddFinger("LeftHandIndex4", "0.994 0.082 0.071", "-0.028 0.83 -0.558");
		AddFinger("LeftHandMiddle1", "0.998 0.053 -0.036", "-0.053 0.998 -0.021");
		AddFinger("LeftHandMiddle2", "0.988 -0.043 -0.147", "-0.1 0.546 -0.832");
		AddFinger("LeftHandMiddle3", "1 0.003 0.02", "0.017 0.347 -0.938");
		AddFinger("LeftHandMiddle4", "0.992 0.017 -0.126", "-0.071 0.898 -0.434");
		AddFinger("LeftHandRing1", "0.976 0.003 -0.219", "-0.021 0.996 -0.081");
		AddFinger("LeftHandRing2", "0.991 -0.114 -0.066", "0.008 0.553 -0.833");
		AddFinger("LeftHandRing3", "0.99 -0.138 0.015", "0.082 0.496 -0.865");
		AddFinger("LeftHandRing4", "0.998 -0.052 -0.032", "0.027 0.848 -0.529");
		AddFinger("LeftHandPinky1", "0.995 0.049 -0.091", "-0.069 0.972 -0.224");
		AddFinger("LeftHandPinky2", "0.949 -0.116 -0.295", "-0.126 0.715 -0.687");
		AddFinger("LeftHandPinky3", "1 -0.003 -0.027", "-0.019 0.647 -0.762");
		AddFinger("LeftHandPinky4", "0.986 -0.121 -0.113", "0.025 0.783 -0.622");
		AddFinger("LeftHandThumb1", "0.063 0.442 0.895", "-0.54 0.769 -0.341");
		AddFinger("LeftHandThumb2", "0.894 0.162 0.418", "-0.163 0.986 -0.033");
		AddFinger("LeftHandThumb3", "0.975 0.102 0.197", "-0.04 0.954 -0.296");
		AddFinger("LeftHandThumb4", "0.948 -0.075 -0.308", "-0.045 0.93 -0.364");
	}
}
