#pragma once

/// ゲームオーバー画面
/// Stage.cpp が「HPが0」「時間切れ」を検知して ChangeScene(Scene::GameOver) を呼ぶ。
/// このシーン中は Stage が更新されないので、プレイ画面は止まったまま。
/// 描画は Scene_Manager が DrawPlay() の上に DrawGameOver() を重ねる。

void InitGameOver(void);
void UpdateGameOver(void);
void DrawGameOver(void);

/// プレイ画面(Stage.cppのDrawStage)に反映する演出の値。
/// 赤い塗りと黒いプレイヤーは、プレイヤーより奥・本体の絵に重ねる必要があるので、Stage側で描く。
struct GameOverEffect {
	float red = 0.0f;            // 画面を染める赤の濃さ(0〜1)。1で完全な赤
	float black = 0.0f;          // プレイヤーの黒さ(0〜1)。1で真っ黒
	float shakeX = 0.0f;         // プレイヤー本体を揺らす量(px)
	float shakeY = 0.0f;
	bool playerHidden = false;   // 赤い光の弾に変わった後はtrue(プレイヤーと触手を描かない)
};

GameOverEffect GetGameOverEffect(void);
void PrepareGameOverStagePlayerDraw(void);
void DrawGameOverStageOverlay(void);
