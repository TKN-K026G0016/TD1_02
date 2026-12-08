#pragma once

// 旧ハードモード用(タイトルからHARD項目は削除済み。他のファイルのビルドを壊さないため残している。
// どこからも使われなくなったら、この enum と GetDifficulty() ごと消してOK)
enum class Difficulty {
	Normal,
	Hard,
};

void InitTitle();
void UpdateTitle();
void DrawTitle();

// 常に Normal を返す
Difficulty GetDifficulty();
