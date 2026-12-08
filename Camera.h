#pragma once
#include "Matrix.h"

void InitCamera(void);
void UpdateCamera(void);

// ラウンド開始演出の間だけ、カメラを等倍・画面中央に固定する(ステージ4の大型アリーナは対象外)。
void HoldCameraNeutral(bool enabled);
// いまの倍率・位置から、通常のプレイ画面の倍率・位置へ frames フレームかけてなめらかに移る。
void BlendCameraToGoal(int frames);

float GetCameraZoom(void);

Matrix3x3 GetWorldToScreenMatrix(void);
// 演出用の画面揺れ。powerはワールド座標単位、framesは継続フレーム数。
void ShakeCamera(float power, int frames);

// ボス戦では画面を固定。旧インターフェースを残して互換性を維持する。
void SetCameraFollowY(float playerWorldY);

// 一瞬だけズームして、部位破壊や大技の重みを出す（追加描画ゼロ）。
void PunchCamera(float zoomAmount, int frames);

// 【スタン連打演出】倍率と注視点だけ変える。追加描画なし。通常は自動で1倍へ復帰。
void SetBossMashCamera(bool enabled, float bossX, float bossY);

void SetLargeArenaCamera(bool enabled, float x = 640.0f, float y = 360.0f);
