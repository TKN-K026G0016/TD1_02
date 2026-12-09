#include "bgm.h"
#include "timer.h"
#include "tool.h"

#include <Novice.h>
#include <algorithm>
#include <cstring>



struct BGM {
	int aHandle = -1;
	float volume = 1.0f;
};

#pragma region 音量
float bgmVolume = 1.0f;
float bgmVolumeMax = 1.0f;

#pragma endregion

static BGM bgms[ToInt(BgmType::Count)] = {};
//現在再生中のBGM
static BgmType currentType = BgmType::None;
//フェード後に再生するBGM
static BgmType nextType = BgmType::None;

//再生中フラグ
static int playHandle = -1;

struct BGMFader {
	ModeBgmFade nowMode = ModeBgmFade::Standby;

	float fadeSpeed = 0.01f;
	float fadeOutSpeed = 0.005f;

	Timer waitPlayTimer{ 15 };   // フェードアウトが終わってから次の曲が始まるまでの間(フレーム)
};
BGMFader bgmFader;

static void StartBgm(BgmType type);

static bool Loops(BgmType type) {
	return type != BgmType::ResultDrum && type != BgmType::ResultFinal;
}

static void ApplyBgmVolume() {
	if (playHandle != -1) {
		Novice::SetAudioVolume(playHandle, bgmVolume * bgms[ToInt(currentType)].volume);
	}
}

static void BgmFade(void) {
	switch (bgmFader.nowMode) {
	case ModeBgmFade::FadeOut: {
		if (bgmVolume > 0.0f) {
			bgmVolume = (std::max)(0.0f, bgmVolume - bgmFader.fadeOutSpeed);
			ApplyBgmVolume();
		}
		else {
			bgmVolume = bgmVolumeMax;
			PlayBgm(BgmType::None);

			bgmFader.nowMode = ModeBgmFade::Standby;
		}
		break;
	}
	case ModeBgmFade::FadeAndChange: {
		if (bgmVolume > 0.0f) {
			bgmVolume = (std::max)(0.0f, bgmVolume - bgmFader.fadeSpeed);
			ApplyBgmVolume();
		}
		else {
			//しばらく時間をおく
			bgmFader.waitPlayTimer.CountUp();
			if (bgmFader.waitPlayTimer.IsReady()) {
				bgmFader.waitPlayTimer.Reset();
				//次の曲を無音から始めて、フェードインさせる
				bgmVolume = 0.0f;
				StartBgm(nextType);
				if (nextType == BgmType::None) {
					bgmVolume = bgmVolumeMax;
					bgmFader.nowMode = ModeBgmFade::Standby;
				}
				else {
					bgmFader.nowMode = ModeBgmFade::FadeIn;
				}
			}
		}
		break;
	}
	case ModeBgmFade::FadeIn: {
		bgmVolume += bgmFader.fadeSpeed;
		if (bgmVolume >= bgmVolumeMax) {
			bgmVolume = bgmVolumeMax;
			bgmFader.nowMode = ModeBgmFade::Standby;
		}
		ApplyBgmVolume();
		break;
	}
	}
}

void InitBgm(void) {
	BGM temp[ToInt(BgmType::Count)] = {
		{0, 0.0f},

		//sample
		{Novice::LoadAudio("./resources/common/mokugyo.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/bgm/title.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/bgm/tutorial.wav"), 0.8f},
		{Novice::LoadAudio("./resources/audio/bgm/opening.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/bgm/opening_peel.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/bgm/opening_eye.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/bgm/stage.wav"), 0.8f},
		{Novice::LoadAudio("./resources/audio/bgm/result_drum.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/bgm/result_final.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/bgm/epilogue.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/bgm/ending.wav"), 1.0f},
		{Novice::LoadAudio("./resources/audio/bgm/gameover.wav"), 1.0f},
	};

	memcpy(bgms, temp, sizeof(bgms));
}

void UpdateBgm(void) {
	// リザルト曲の自然終了後は同じ場面で鳴り直さない。切り替え待ちの曲はそのまま引き継ぐ。
	if (!Loops(currentType) && playHandle != -1 && Novice::IsPlayingAudio(playHandle) != 1) {
		playHandle = -1;
		bgmVolume = 0.0f;
		if (bgmFader.nowMode == ModeBgmFade::FadeIn) bgmFader.nowMode = ModeBgmFade::Standby;
	}
	BgmFade();
}

static void StartBgm(BgmType type) {
	//今の曲を止める
	if (playHandle != -1) {
		Novice::StopAudio(playHandle);
		playHandle = -1;
	}
	currentType = type;
	if (type == BgmType::None) {
		return;
	}
	playHandle = Novice::PlayAudio(bgms[ToInt(type)].aHandle, Loops(type), bgms[ToInt(type)].volume * bgmVolume);
}

void PlayBgm(BgmType type) {
	//同じBGMの場合スキップ
	if (currentType == type) {
		return;
	}

	//曲が切り替わるので、途中だったフェードと音量は戻す
	bgmVolume = bgmVolumeMax;
	bgmFader.nowMode = ModeBgmFade::Standby;
	StartBgm(type);
}

void PlayBgmFade(BgmType type, float speed) {
	const float sp = (speed > 0.0f) ? speed : 0.02f;

	//すでに切り替え中なら、行き先だけ更新
	if (bgmFader.nowMode == ModeBgmFade::FadeAndChange) {
		nextType = type;
		return;
	}
	//同じ曲が流れている(フェードアウト中は除く)なら何もしない
	if (currentType == type && bgmFader.nowMode != ModeBgmFade::FadeOut) {
		return;
	}

	bgmFader.fadeSpeed = sp;
	if (playHandle == -1) {
		//何も流れていない: 無音から始めてフェードイン
		bgmVolume = 0.0f;
		StartBgm(type);
		bgmFader.nowMode = ModeBgmFade::FadeIn;
	}
	else {
		//流れている: フェードアウト → 次の曲をフェードイン
		nextType = type;
		bgmFader.waitPlayTimer.Reset();
		bgmFader.nowMode = ModeBgmFade::FadeAndChange;
	}
}

void PauseBgm(void) {
	Novice::PauseAudio(playHandle);
}

void ResumeBgm(void) {
	Novice::ResumeAudio(playHandle);
}

void ChangeModeBgmFade(ModeBgmFade mode, float speed) {
	//同じフェードが既に進んでいる時は、やり直さない(毎フレーム呼ばれても大丈夫)
	if (bgmFader.nowMode == mode && mode != ModeBgmFade::Standby) {
		return;
	}
	bgmFader.fadeSpeed = (speed > 0.0f) ? speed : 0.01f;
	bgmFader.fadeOutSpeed = (speed > 0.0f) ? speed : 0.005f;
	bgmFader.nowMode = mode;
}

void ChangeNextBgmType(BgmType type) {
	nextType = type;
}

void SetBgmMasterVolume(float volume) {
	if (volume < 0.0f) { volume = 0.0f; }
	if (volume > 1.0f) { volume = 1.0f; }
	bgmVolumeMax = volume;
	//フェード中でなければ今の音量も合わせる(フェード中は、目標だけ変えてフェードに任せる)
	if (bgmFader.nowMode == ModeBgmFade::Standby || bgmVolume > bgmVolumeMax) {
		bgmVolume = bgmVolumeMax;
	}
	if (playHandle != -1 && currentType != BgmType::None) {
		Novice::SetAudioVolume(playHandle, bgmVolume * bgms[ToInt(currentType)].volume);
	}
}
