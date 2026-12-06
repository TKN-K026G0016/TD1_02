#include "Settings.h"
#include "Bgm.h"
#include "Se.h"

#include <Novice.h>
#include <cstdio>

namespace {

const char kSettingsFile[] = "./option.cfg";

int bgmStep = kVolumeStepMax;
int seStep = kVolumeStepMax;
bool vibrationEnabled = true;
bool fullscreen = false;

int ClampStep(int v) {
	if (v < 0) { return 0; }
	if (v > kVolumeStepMax) { return kVolumeStepMax; }
	return v;
}

void ApplyBgm() { SetBgmMasterVolume(static_cast<float>(bgmStep) / kVolumeStepMax); }
void ApplySe() { SetSeMasterVolume(static_cast<float>(seStep) / kVolumeStepMax); }

// ウィンドウモードの切り替え。
void ApplyFullscreen() { Novice::SetWindowMode(fullscreen ? kFullscreen : kWindowed); }

}  // namespace

void InitSettings(void) {
	FILE* fp = nullptr;
	if (fopen_s(&fp, kSettingsFile, "r") == 0 && fp) {
		int b = 0, s = 0, v = 0, f = 0;
		if (fscanf_s(fp, "%d %d %d %d", &b, &s, &v, &f) == 4) {
			bgmStep = ClampStep(b);
			seStep = ClampStep(s);
			vibrationEnabled = (v != 0);
			fullscreen = (f != 0);
		}
		fclose(fp);
	}
	ApplyBgm();
	ApplySe();
	if (fullscreen) { ApplyFullscreen(); }
}

void SaveSettings(void) {
	FILE* fp = nullptr;
	if (fopen_s(&fp, kSettingsFile, "w") == 0 && fp) {
		fprintf(fp, "%d %d %d %d\n", bgmStep, seStep, vibrationEnabled ? 1 : 0, fullscreen ? 1 : 0);
		fclose(fp);
	}
}

int GetBgmVolumeStep(void) { return bgmStep; }
int GetSeVolumeStep(void) { return seStep; }
bool GetVibrationEnabled(void) { return vibrationEnabled; }
bool GetFullscreen(void) { return fullscreen; }

void SetBgmVolumeStep(int step) { bgmStep = ClampStep(step); ApplyBgm(); }
void SetSeVolumeStep(int step) { seStep = ClampStep(step); ApplySe(); }
void SetVibrationEnabled(bool enabled) { vibrationEnabled = enabled; }
void SetFullscreen(bool enabled) {
	if (fullscreen == enabled) { return; }
	fullscreen = enabled;
	ApplyFullscreen();
}
