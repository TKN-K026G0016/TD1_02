#pragma once

/// Bgmの登録から再生までの手順
/// 
/// 0. 使いたいファイルで #include "Bgm.h" をする
/// 
/// 1. Bgm.hのBgmTypeにBgmの名前を追加(他と混ざらないように)
/// 
/// 2. Bgm.cppのBgmInit内に例に沿って中身を記述(Bgm同士の順番に気を付けて)
/// 
/// 3. PlayBgm()で再生(用途によって関数を使い分ける)
///		PlayBgm(BgmType:: sample);

enum class BgmType {
	//BGMなし
	None,

	Sample,

	Title,          // タイトル画面
	Tutorial,       // チュートリアル(最初の「やりますか?」は無音)
	Opening,        // OP: 画像(説明文)が流れるところ
	OpeningPeel,    // OP: 背景が吹き飛ばされてから、箱を開けるまで
	OpeningEye,     // OP: 黒丸が出てきてから、ゲートをくぐるまで
	Stage,          // ラウンド開始演出のあと〜第4ボス撃破まで
	ResultDrum,     // リザルト: スコアカウント中(ドラムロール)
	ResultFinal,    // リザルト: スコア確定後
	Epilogue,       // リザルトを閉じたあと(第4ボス後の会話)
	Ending,         // エンディング
	GameOver,       // GAME OVER 表示中

	Count
};

enum class ModeBgmFade {
	Standby,
	//フェード後に曲変更(次の曲はChangeNextBgmTypeで宣言)
	FadeAndChange,
	//フェードアウト
	FadeOut,
	//フェードイン(PlayBgmFadeが内部で使う)
	FadeIn
};

void InitBgm(void);

void UpdateBgm(void);

/// <summary>
/// BGM再生
/// </summary>
/// <param name="type">次のBGM</param>
void PlayBgm(BgmType type);

/// <summary>
/// BGMをフェードで切り替え(今の曲をフェードアウト → 少し間をおいて次の曲をフェードイン)。
/// 何も流れていない時は、フェードインだけで始まる。同じ曲が流れていれば何もしない
/// </summary>
/// <param name="type">次のBGM</param>
/// <param name="speed">1フレームに変える音量(0〜1)。大きいほど速い。0以下なら0.02(約0.8秒)</param>
void PlayBgmFade(BgmType type, float speed = 0.0f);

/// <summary>
/// 再生中のBGM一時停止
/// </summary>
void PauseBgm(void);

/// <summary>
/// 一時停止中のBGM再生
/// </summary>
void ResumeBgm(void);

/// <summary>
/// BGMフェードモード変更
/// </summary>
/// <param name="mode">フェードモード</param>
/// <param name="speed">1フレームに下げる音量(0〜1)。0以下なら標準の速さ(FadeOut=0.005 / FadeAndChange=0.01)</param>
void ChangeModeBgmFade(ModeBgmFade mode, float speed = 0.0f);

/// <summary>
/// フェード後の次の曲再生
/// </summary>
/// <param name="type">次の曲</param>
void ChangeNextBgmType(BgmType type);

/// <summary>
/// BGM全体の音量(0〜1)。OPTIONの設定から呼ばれる。再生中のBGMにもすぐ反映される
/// </summary>
/// <param name="volume">0.0〜1.0</param>
void SetBgmMasterVolume(float volume);