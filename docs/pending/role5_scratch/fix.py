import sys
d=sys.argv[1]
def rep(f,pairs):
    s=open(d+f,encoding='utf8').read()
    for a,b,n in pairs:
        assert s.count(a)==n,(f,a,s.count(a)); s=s.replace(a,b)
    open(d+f,'w',newline='\n',encoding='utf8').write(s)
rep('/DNIPlaytestRunner.h',[
('''	// Running
	bool Tick''','''	/** Mouse aiming of a mirror that lags behind the hand: steers by where the sent counts should end up. */
	struct FAimer
	{
		FVector2D Goal = FVector2D::ZeroVector;
		double Quiet = 0.0;
		bool bStarted = false;
	};

	// Running
	bool Tick''',1),
('	void CalibrateLook();','''	bool SteerAim(FAimer& Aimer, const FVector2D& Want, double ToleranceDeg);
	/** Keeps the light on one plant as it gets taller, until it is ripe or the time runs out. */
	void GrowUntilRipe(int32 Index, double Timeout, double GiveUpAt);
	/** Sends this many counts on each of the next Frames frames. */
	void Pulse(int32 CountsX, int32 CountsY, int32 Frames);
	void CalibrateLook();''',1),
('	static bool IsRock(const FHitResult& Hit);','''	static bool IsRock(const UPrimitiveComponent* Component);
	bool IsEquipment(const AActor* Actor, const UPrimitiveComponent* Component) const;''',1),
('class UGameInstance;\n','class UGameInstance;\nclass UPrimitiveComponent;\n',1),
('double WallLimit = 900.0;','double WallLimit = 1500.0;',1),
])
rep('/DNIPlaytestRunner.cpp',[
('#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"\n','',1),
('		const FInputDeviceId Device = IPlatformInputDeviceMapper::Get().GetDefaultInputDevice();\n','',1),
('	const FInputDeviceId Device = IPlatformInputDeviceMapper::Get().GetDefaultInputDevice();\n','',1),
('(nullptr, Device, ','(nullptr, DefaultDevice(), ',3),
('	static bool SameGrowth','''	/** Keyboard and mouse are device 0 on Windows. Asking the device mapper would need the ApplicationCore module. */
	static FInputDeviceId DefaultDevice()
	{
		return FInputDeviceId::CreateFromInternalId(0);
	}

	static bool SameGrowth''',1),
])
