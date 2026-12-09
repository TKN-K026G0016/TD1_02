#pragma once

/// Seの登録から再生までの手順
/// 
/// 0. 使いたいファイルで #include "se.h" をする
/// 
/// 1. se.hのSeTypeにSeの名前を追加(他と混ざらないように)
/// 
/// 2. se.cppのSeInit内に例に沿って中身を記述(Se同士の順番に気を付けて)
/// 
/// 3. PlaySe()で再生(用途によって関数を使い分ける)
///		PlaySe(SeType::Confirm);

enum class SeType {
	//Menu
	Confirm,
	Cancel,
	MoveCursor,

	GameStartJingle,

	Pause,

	//Player

	Jump,

	ShootTenacle,
	TentacleJump,

	WingScrew,
	BreakPartsByWing,
	BreakPartsByPeelOff1,
	BreakPartsByPeelOff2,
	HitFinishRush,

	DamagePlayer,
	RecoveryPlayer,
	AlarmPlayer,
	DeadPlayer,

	//Boss
	BossDown,

	MoveArm,
	ShootObj,
	ReflectGyro,

	FlyCutter,
	MissileSearch,
	PassForm2,

	Frog,
	Thunder,
	SearchAlarm,
	Explosion,

	NapalmFlame,
	ShootBullet,
	ReadyCutter,

	//Stage
	Ready,
	Go,

	//Event
	SceneChange,
	MessageSkip,
	VoicePlayer,
	VoiceBoss,
	ShoutPlayer1,	//エンディングの主人公の叫び1
	ShoutPlayer2,	//叫び2
	ShoutPlayer3,	//叫び3
	FusionBossToObj,
	WarningEventJingle,
	KnockOut,

	//Tutorial
	WakabaCombine,

	//Result
	ClearJingle,
	DrumRoll,
	CountUpScore,
	BonusScore,
	RankUp,

	Count
};

void InitSe(void);

void PlaySe(SeType type);

void PlaySeContinuous(SeType type);

void StopPlayingSe(SeType type);

bool CheckIsPlayingSe(SeType type);

/// <summary>
/// SE全体の音量(0〜1)。OPTIONの設定から呼ばれる
/// </summary>
/// <param name="volume">0.0〜1.0</param>
void SetSeMasterVolume(float volume);
