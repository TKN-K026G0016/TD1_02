#include "se.h"
#include "tool.h"

#include <Novice.h>

struct SE {
	int aHandle = -1;
	float volume = 1.0f;
	//再生中かの状態
	int pHandle = -1;
};
static SE ses[ToInt(SeType::Count)] = {};

#pragma region データ: 音量
float seVolume = 1.0f;

#pragma endregion


void InitSe(void) {
	const SE temp[] = {
		//Menu
		{Novice::LoadAudio("./resources/audio/se/menu/confirm.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/se/menu/cancel.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/se/menu/move_cursor.wav"), 1.0f},

		{Novice::LoadAudio("./resources/audio/se/menu/game_start.wav"), 1.0f},

		{Novice::LoadAudio("./resources/audio/se/menu/pause.wav"), 1.0f},

		//Player

		{Novice::LoadAudio("./resources/audio/se/player/jump.wav"), 1.0f},

		{Novice::LoadAudio("./resources/audio/se/player/shoot_tentacle.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/se/player/grip_jump.wav"), 1.0f},

		{Novice::LoadAudio("./resources/audio/se/player/wind_screw.wav"), 0.4f},
		{Novice::LoadAudio("./resources/audio/se/player/break_by_wind.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/se/player/peel_off_3.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/se/player/peel_off_2.wav"), 0.5f},
		{Novice::LoadAudio("./resources/audio/se/player/hit_finish_rush.wav"), 1.0f},

		{Novice::LoadAudio("./resources/audio/se/player/damage.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/se/player/recovery.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/se/player/warning_alarm.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/se/player/dead.wav"), 1.0f},

		//Boss
		{Novice::LoadAudio("./resources/audio/se/boss/down.wav"), 1.0f},

		{Novice::LoadAudio("./resources/audio/se/boss/arm.mp3"), 0.5f},
		{Novice::LoadAudio("./resources/audio/se/boss/shoot_obj.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/se/boss/reflect_gyro.wav"), 1.0f},

		{Novice::LoadAudio("./resources/audio/se/boss/fly_cutter.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/se/boss/missile_search.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/se/boss/pass_form2.wav"), 1.0f},

		{Novice::LoadAudio("./resources/audio/se/boss/frog.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/se/boss/thunder.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/se/boss/search.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/se/boss/explosion.wav"), 1.0f},

		{Novice::LoadAudio("./resources/audio/se/boss/napalm_flame.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/se/boss/shoot_bullet.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/se/boss/ready_cutter.wav"), 0.75f},

		//Stage
		{Novice::LoadAudio("./resources/audio/se/stage/ready.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/se/stage/go.wav"), 1.0f},

		//Event
		{Novice::LoadAudio("./resources/audio/se/event/scene_change.wav"), 1.0f},

		{Novice::LoadAudio("./resources/audio/se/event/message_skip.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/se/event/voice_player.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/se/event/voice_boss.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/se/event/shout_1.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/se/event/shout_2.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/se/event/shout_3.wav"), 1.0f},

		{Novice::LoadAudio("./resources/audio/se/event/fusion_obj.mp3"), 1.0f},
		{Novice::LoadAudio("./resources/audio/se/event/warning_jingle.wav"), 1.0f},

		{Novice::LoadAudio("./resources/audio/se/event/knock_out.wav"), 1.0f},

		//Tutorial
		{Novice::LoadAudio("./resources/audio/se/tutorial/wakaba_combine.wav"), 1.0f},

		//Result
		{Novice::LoadAudio("./resources/audio/se/result/clear_jingle.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/se/result/drumroll.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/se/result/count_up_score.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/se/result/bonus.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/se/result/rank_up.wav"), 1.0f},

	};

	static_assert(sizeof(temp) == sizeof(ses));
	memcpy(ses, temp, sizeof(ses));
}

void PlaySe(SeType type) {
	ses[ToInt(type)].pHandle = Novice::PlayAudio(ses[ToInt(type)].aHandle, false, ses[ToInt(type)].volume * seVolume);
}

/// <summary>
/// Seのループ再生処理
/// </summary>
/// <param name="type">Seの種類</param>
void PlaySeContinuous(SeType type) {
	if (Novice::IsPlayingAudio(ses[ToInt(type)].pHandle) != 1) {
		ses[ToInt(type)].pHandle = Novice::PlayAudio(ses[ToInt(type)].aHandle, true, ses[ToInt(type)].volume * seVolume);
	}
}

/// <summary>
/// 再生中のSEを停止
/// </summary>
/// <param name="type">Seの種類</param>
void StopPlayingSe(SeType type) {
	if (Novice::IsPlayingAudio(ses[ToInt(type)].pHandle) == 1) {
		Novice::StopAudio(ses[ToInt(type)].pHandle);
	}
}

/// <summary>
/// 指定SEが再生中か
/// </summary>
/// <param name="type"></param>
/// <returns></returns>
bool CheckIsPlayingSe(SeType type) {
	//再生中であれば
	if (Novice::IsPlayingAudio(ses[ToInt(type)].pHandle) == 1) {
		return true;
	}
	else {
		return false;
	}
}

/// <summary>
/// SE全体の音量(0〜1)
/// </summary>
void SetSeMasterVolume(float volume) {
	if (volume < 0.0f) { volume = 0.0f; }
	if (volume > 1.0f) { volume = 1.0f; }
	seVolume = volume;
}
