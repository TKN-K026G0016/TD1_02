#pragma once

/// ゲーム全体の設定(タイトルのOPTIONで変更する)
///
/// ・BGM音量 / SE音量 は 0〜kVolumeStepMax の段階(10段階 = 10%刻み)
/// ・振動 OFF の時は StartVibration() が何もしない
/// ・フルスクリーンは変更した瞬間に反映される
/// ・設定は ./option.cfg に保存され、次回起動時に読み込まれる

const int kVolumeStepMax = 10;

/// <summary>
/// 設定ファイルを読み込んで、音量とウィンドウモードに反映する(InitBgm / InitSe のあとに呼ぶ)
/// </summary>
void InitSettings(void);

/// <summary>
/// 設定をファイルに保存する(OPTIONを閉じた時に呼ばれる)
/// </summary>
void SaveSettings(void);

int GetBgmVolumeStep(void);
int GetSeVolumeStep(void);
bool GetVibrationEnabled(void);
bool GetFullscreen(void);

/// <summary>BGM音量(0〜kVolumeStepMax)。すぐ反映</summary>
void SetBgmVolumeStep(int step);
/// <summary>SE音量(0〜kVolumeStepMax)。すぐ反映</summary>
void SetSeVolumeStep(int step);
/// <summary>コントローラーの振動 ON/OFF</summary>
void SetVibrationEnabled(bool enabled);
/// <summary>フルスクリーン ON/OFF。すぐ反映</summary>
void SetFullscreen(bool enabled);
