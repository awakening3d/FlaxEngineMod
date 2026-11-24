using System;
using FlaxEngine;


public class PlayerScript : Script
{
    public CharacterController PlayerController;
    public Actor CameraTarget;
    public Camera Camera;
	public Light light;

    public Model SphereModel;

    public float CameraSmoothing = 20.0f;

    public bool CanJump = true;
    public bool UseMouse = true;
    public float JumpForce = 800;

    public float Friction = 8.0f;
    public float GroundAccelerate = 5000;
    public float AirAccelerate = 10000;
    public float MaxVelocityGround = 400;
    public float MaxVelocityAir = 200;
	
	
	
	// 脚步声
	public AudioSource FootstepSource;          // 拖入玩家身上的 AudioSource
	public AudioClip[] FootstepClips;           // 按顺序放入音效
	public float FootstepVolume = 1.0f;        // 基础音量 0~1
	public float FootstepVolumeRandom = 0.1f;  // 随机浮动幅度 ±0.1	
	public float FootstepInterval = 200.0f;     // 每移动多少单位播放一次（需根据场景尺度调整）
	public AudioClip LandingClip;       // 落地音效资源

	public AudioClip BallHitClip;   // 炮弹碰撞音效，在编辑器里拖入
	public float BallHitVolume = 1.0f;	


	// 雪地压痕
	public float FootstepRadius = 20.0f;
	public float FootstepPressure = 0.9f;
	public float FootstepSideOffset = 35.0f;   // 左右脚在玩家局部 X 方向的偏移量

	private float _distanceAccumulator;
	private Vector3 _lastPosition;
	private bool _nextFootIsLeft = true;       // 左右脚交替状态	

	

    private Vector3 _velocity;
    private bool _jump;
    private float _pitch;
    private float _yaw;
    private float _horizontal;
    private float _vertical;
	private bool _wasGrounded = true;   // 新增字段，初始设为 true，避免出生时误触发


	public override void OnStart()
	{
		_lastPosition = PlayerController.Position;
	}


    // Adds the movement and rotation to the camera (as input).
    public void AddMovementRotation(float horizontal, float vertical, float pitch, float yaw)
    {
        _pitch += pitch;
        _yaw += yaw;
        _horizontal += horizontal;
        _vertical += vertical;
    }

    public override void OnUpdate()
    {
		if (UIManager.IsUIOpen) return; 
        if (UseMouse)
        {
            // Cursor
            //Screen.CursorVisible = false;
            //Screen.CursorLock = CursorLockMode.Locked;

            // Mouse
            var mouseDelta = new Float2(Input.GetAxis("Mouse X"), Input.GetAxis("Mouse Y"));
            _pitch = Mathf.Clamp(_pitch + mouseDelta.Y, -88, 88);
            _yaw += mouseDelta.X;
        }

        // Jump
        if (CanJump && Input.GetAction("Jump"))
            _jump = true;
		
		// Switch
		if (Input.GetAction("Switch")) {
			if (light) {
				light.IsActive = !light.IsActive;
			}
		}

        // Shoot
        if (Input.GetAction("Fire"))
        {
            var ball = new RigidBody
            {
                Name = "Bullet",
                StaticFlags = StaticFlags.None,
                UseCCD = true,
            };
            var ballModel = new StaticModel
            {
                Model = SphereModel,
                Parent = ball,
                StaticFlags = StaticFlags.None
            };
            var ballCollider = new SphereCollider
            {
                Parent = ball,
                StaticFlags = StaticFlags.None
            };
            ball.Transform = new Transform(
                CameraTarget.Position + Horizontal(CameraTarget.Direction) * 70.0f,
                Quaternion.Identity,
                new Vector3(0.1f));
            Level.SpawnActor(ball);
			Destroy(ball, 3.0f);
			
			var ballScript = ball.AddScript<Ball>();
			ballScript.HitClip = BallHitClip;
			ballScript.HitVolume = BallHitVolume;

			// 给球挂一个 AudioSource 用于播放碰撞音
			var hitSource = ball.AddChild<AudioSource>();
			hitSource.Name = "HitSource";
			hitSource.Clip = BallHitClip;      // 可选，PlayMixed 不依赖主 Clip
			hitSource.AllowSpatialization = true;
			ballScript.HitSource = hitSource;
	
            ball.LinearVelocity = CameraTarget.Direction * 600.0f;
			
			
        }
    }

    private Vector3 Horizontal(Vector3 v)
    {
        return new Vector3(v.X, 0, v.Z);
    }

    public override void OnFixedUpdate()
    {
		if (UIManager.IsUIOpen) return; 
        // Update camera
        var camTrans = Camera.Transform;
        var camFactor = Mathf.Saturate(CameraSmoothing * Time.DeltaTime);
		
		// 身体偏航跟随鼠标水平
		PlayerController.Orientation = Quaternion.Euler(0, _yaw, 0);

		// 头部只做俯仰，避免与父级偏航叠加
		CameraTarget.LocalOrientation = Quaternion.Lerp(CameraTarget.LocalOrientation, Quaternion.Euler(_pitch, 0, 0), camFactor);
		
        camTrans.Translation = Vector3.Lerp(camTrans.Translation, CameraTarget.Position, camFactor);
        camTrans.Orientation = CameraTarget.Orientation;
        Camera.Transform = camTrans;


        var inputH = Input.GetAxis("Horizontal") + _horizontal;
        var inputV = Input.GetAxis("Vertical") + _vertical;
        _horizontal = 0;
        _vertical = 0;

        var velocity = new Vector3(inputH, 0.0f, inputV);
        velocity.Normalize();
		velocity = Vector3.Transform(velocity, Quaternion.Euler(0, _yaw, 0));

        if (PlayerController.IsGrounded)
        {
            velocity = MoveGround(velocity.Normalized, Horizontal(_velocity));
            velocity.Y = -Mathf.Abs(Physics.Gravity.Y * 0.5f);
        }
        else
        {
            velocity = MoveAir(velocity.Normalized, Horizontal(_velocity));
            velocity.Y = _velocity.Y;
        }

        // Fix direction
        if (velocity.Length < 0.05f)
            velocity = Vector3.Zero;

        // Jump
        if (_jump && PlayerController.IsGrounded)
            velocity.Y = JumpForce;
        _jump = false;

        // Apply gravity
        velocity.Y += -Mathf.Abs(Physics.Gravity.Y * 2.5f) * Time.DeltaTime;

        // Check if player is not blocked by something above head
        if ((PlayerController.Flags & CharacterController.CollisionFlags.Above) != 0)
        {
            if (velocity.Y > 0)
            {
                // Player head hit something above, zero the gravity acceleration
                velocity.Y = 0;
            }
        }

        // Move
        PlayerController.Move(velocity * Time.DeltaTime);
        _velocity = velocity;
		
		
		// 落地检测: 从空中变为着地时生成压痕
		bool isGrounded = PlayerController.IsGrounded;
		if (isGrounded && !_wasGrounded)
		{
			_distanceAccumulator = 0;   // 落地后重新累积
			
			// 落地瞬间, 左右脚各一个压痕
			SpawnFootprint(true);
			SpawnFootprint(false);
			
			if (FootstepSource != null && LandingClip != null)
			{
				//FootstepSource.Volume = FootstepVolume;
				//FootstepSource.Clip = LandingClip;
				FootstepSource.PlayMixed(LandingClip,FootstepVolume );
			}			
		}
		_wasGrounded = isGrounded;		
		
		// 脚步声逻辑
		if (PlayerController.IsGrounded)
		{
			float moved = Vector3.Distance(PlayerController.Position, _lastPosition);
			_distanceAccumulator += moved;

			// 用水平速度判断是否在"走"（排除原地微动）
			var horizontalVelocity = new Vector3(_velocity.X, 0, _velocity.Z);
			if (_distanceAccumulator >= FootstepInterval && horizontalVelocity.Length > 10.0f)
			{
				_distanceAccumulator = 0;
				footstep(_nextFootIsLeft);
				_nextFootIsLeft = !_nextFootIsLeft;
			}
		}
		else
		{
			// 在空中时不累积距离，避免落地瞬间连续触发
			_distanceAccumulator = 0;
		}

		_lastPosition = PlayerController.Position;
	
    }
	
    // accelDir: normalized direction that the player has requested to move (taking into account the movement keys and look direction)
    // prevVelocity: The current velocity of the player, before any additional calculations
    // accelerate: The server-defined player acceleration value
    // maxVelocity: The server-defined maximum player velocity (this is not strictly adhered to due to strafejumping)
    private Vector3 Accelerate(Vector3 accelDir, Vector3 prevVelocity, float accelerate, float maxVelocity)
    {
        float projVel = (float)Vector3.Dot(prevVelocity, accelDir); // Vector projection of Current velocity onto accelDir
        float accelVel = accelerate * Time.DeltaTime; // Accelerated velocity in direction of movement

        // If necessary, truncate the accelerated velocity so the vector projection does not exceed max velocity
        if (projVel + accelVel > maxVelocity)
            accelVel = maxVelocity - projVel;

        return prevVelocity + accelDir * accelVel;
    }

    private Vector3 MoveGround(Vector3 accelDir, Vector3 prevVelocity)
    {
        // Apply Friction
        var speed = prevVelocity.Length;
        if (Math.Abs(speed) > 0.01f) // To avoid divide by zero errors
        {
            var drop = speed * Friction * Time.DeltaTime;
            prevVelocity *= Mathf.Max(speed - drop, 0) / speed; // Scale the velocity based on friction
        }

        // GroundAccelerate and MaxVelocityGround are server-defined movement variables
        return Accelerate(accelDir, prevVelocity, GroundAccelerate, MaxVelocityGround);
    }

    private Vector3 MoveAir(Vector3 accelDir, Vector3 prevVelocity)
    {
        // air_accelerate and max_velocity_air are server-defined movement variables
        return Accelerate(accelDir, prevVelocity, AirAccelerate, MaxVelocityAir);
    }


	private void footstep(bool left)
	{
		// 1. 播放脚步声
		if (FootstepSource != null && FootstepClips != null && FootstepClips.Length > 0)
		{
			int index = RandomUtil.Random.Next(0, FootstepClips.Length);
			// 基础音量 + 随机浮动，再钳制到合法范围
			float volumeOffset = (RandomUtil.Rand() * 2.0f - 1.0f) * FootstepVolumeRandom;
			
			//FootstepSource.Volume = Mathf.Clamp(FootstepVolume + volumeOffset, 0.0f, 1.0f);
			//FootstepSource.Clip = FootstepClips[index];
			FootstepSource.PlayMixed( FootstepClips[index],
				Mathf.Clamp(FootstepVolume + volumeOffset, 0.0f, 1.0f) );
		}

		// 2. 生成雪地压痕
		SpawnFootprint(left);
	}
	
	private void SpawnFootprint(bool left)
	{
		Actor snowManagerActor = Actor.Scene.FindActor("SnowManager");
		if (snowManagerActor == null)
		{
			Debug.LogWarning("SpawnFootprint: can not find SnowManager Actor");
			return;
		}

		SnowDepthRTManager snowMgr = snowManagerActor.GetScript<SnowDepthRTManager>();
		if (snowMgr == null)
		{
			Debug.LogWarning("SpawnFootprint: SnowManager has no [SnowDepthRTManager] script");
			return;
		}

		// 玩家脚下位置（PlayerController 底部中心）
		Vector3 footWorldPos = PlayerController.Position;

		// 按玩家朝向在局部 X 方向左右偏移
		Vector3 sideDir = PlayerController.Transform.TransformDirection(Vector3.Right);
		float sideSign = left ? -1.0f : 1.0f;
		footWorldPos += sideDir * (FootstepSideOffset * sideSign);

		Vector2 footWorldXZ = new Vector2(footWorldPos.X, footWorldPos.Z);
		snowMgr.DrawFootprint(footWorldXZ, FootstepRadius, FootstepPressure);
	}	

    public override void OnDebugDraw()
    {
        var trans = PlayerController.Transform;
        DebugDraw.DrawWireCapsule(trans.Translation, trans.Orientation * Quaternion.Euler(90, 0, 0), PlayerController.Radius, PlayerController.Height, Color.Blue);
    }
}
