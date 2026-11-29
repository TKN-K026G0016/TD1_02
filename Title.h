#pragma once

// タイトル画面で選んだモード。ゲーム側で「Hardなら被ダメージ2倍」のように使える。
enum class Difficulty {
	Normal,
	Hard,
};

void InitTitle();
void UpdateTitle();
void DrawTitle();

// タイトル画面で最後に選ばれたモード(まだ選んでいなければ Normal)
Difficulty GetDifficulty();
