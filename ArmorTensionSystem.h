#pragma once
#include "ExactPlayerBattle.h"
#include "PeelEditorSettings.h"
#include "BossCombatEditorSettings.h"
#include <cmath>

#include "Effect.h"
#include "Se.h"
#include "Input.h"
#include "Camera.h"
#include "Timer.h"

#pragma region データ: 振動演出

static constexpr float kBreakWindScrewShakeCameraPow = 10.0f;
//緩め中のコントローラ振動量
static constexpr float kWindScrewShakeGamepadPow = 0.1f;
static constexpr int kWindScrewShakeGamepadTime = 2;

//引き剝がしで破壊時のコントローラ振動量
static constexpr float kBreakPeelOffShakeCameraPow = 30.0f;
static constexpr float kBreakPeelOffShakeGamepadPow = 0.7f;
static constexpr int kBreakPeelOffShakeGamepadTime = 30;

//緩みはずし時の揺れ・振動量
static constexpr float kLoosenDropShakeCameraPow = 2.0f;
static constexpr float kLoosenDropShakeGamepadPow = 0.15f;
static constexpr int kLoosenDropShakeGamepadTime = 6;

#pragma endregion

#pragma region データ: PieceEffect

static Timer createPieceTimer{ 7 };

static constexpr unsigned int kPieceColor[3] = {
	0x584f55FF,
	0x7c3434FF,
	0x494e1fFF
};

#pragma endregion


// Boss-side armor mechanics. The sample player remains responsible for
// physics, two-arm grappling and its 96-segment tentacle rendering.
class ArmorTensionSystem {
public:
	static constexpr int kMaxParts = PeelEditor::kTargetCount;

	//通常の必要張力
	static constexpr float kBaseRequiredTension = 400.0f;
	//最低の必要張力
	static constexpr float kLowestRequiredTension = 160.0f;

	//引き剝がしによる連鎖スイッチ
	static constexpr bool kPeelOffShockSwitch = true;
	//引き剝がしによる周囲のネジへのダメージ量
	static constexpr float kPeelOffShockDamage = 0.5f;
	//引き剝がしによる衝撃の効果範囲
	static constexpr float kPeelOffShockRadius = 300.0f;


	void SetForm(int form) { form_ = form; }


	void Reset() {
		for (int i = 0;i < kMaxParts;++i) {
			loosen_[i] = 0.0f;
			hitCooldown_[i] = 0;
			pendingChainBreak_[i] = false;
		}

		displayTarget_ = -1; lastGap_ = 0.0f; resultFrames_ = 0; success_ = false;
		for (int h = 0; h < 2; ++h) previousGrip_[h] = -1;
		for (int i = 0; i < kMaxParts; ++i) hitCooldown_[i] = 0;



	}

	unsigned int GetPieceColor(void) const {
		switch (form_) {
			//form1
		case 0:
			return kPieceColor[0];
		case 1:
			return kPieceColor[1];
		case 3:
			return kPieceColor[2];
		}

		return WHITE;
	}

	/// <summary>
	/// ゆるみ度の上昇や破壊処理
	/// </summary>
	/// <param name="snap"></param>
	/// <param name="fixedCount"></param>
	/// <param name="partCount"></param>
	/// <param name="gripPoints"></param>
	/// <param name="gripPointCount"></param>
	/// <returns></returns>
	int Update(const ExactPlayerBattle::Snapshot& snap, int fixedCount, int partCount,
		const Vector2* gripPoints, int gripPointCount) {

		if (resultFrames_ > 0) --resultFrames_;
		for (int i = 0; i < kMaxParts; ++i) {
			if (hitCooldown_[i] > 0) {
				--hitCooldown_[i];
			}
		}

		const int chained = ConsumeChainBreak(fixedCount, partCount, gripPoints, gripPointCount);
		if (chained >= 0) return chained;

		// ネジに「新しく接続した瞬間」だけ緩み度を加算する。
		// 掴み続けた時間・巻き取り量は緩み度に影響しない。
		for (int h = 0; h < 2; ++h) {
			const int grip = snap.handGripIndex[h];
			const int part = grip - fixedCount;
			if (grip != previousGrip_[h] && part >= 0 && part < partCount &&
				part < kMaxParts && part > 0 && part < partCount && part != 9 &&
				grip < gripPointCount && gripPoints &&
				gripPoints[grip].x < 10000.f && hitCooldown_[part] == 0) {
				const float dx = gripPoints[grip].x - snap.position.x;
				const float dy = gripPoints[grip].y - snap.position.y;
				const float distance = std::sqrt(dx * dx + dy * dy);
				const auto& tuning = BossCombatEditor::values;
				const float span = tuning.hitMaxDistance - tuning.hitMinDistance;
				const float rate = span > 0.001f ? Clamp01((distance - tuning.hitMinDistance) / span) : 1.0f;
				const float gain = tuning.hitMinLoosen +
					(tuning.hitMaxLoosen - tuning.hitMinLoosen) * rate;

				//===================
				//ゆるみ度が上昇する処理
				//===================
				loosen_[part] = Clamp01(loosen_[part] + gain / PeelEditor::Resistance(form_, part));
				displayTarget_ = part;
				hitCooldown_[part] = tuning.hitCooldownFrames;
				//エフェクト生成
				Vector2 screwPosition = gripPoints[grip];
				CreateWindScrewEffect(screwPosition, TypeDrawEffect::UI);
				for (int i = 0; i < 2; i++) {
					CreatePieceEffect(screwPosition, GetPieceColor(), TypePieceEffect::S, TypeDrawEffect::Obj);
				}

				//Se
				if (!CheckIsPlayingSe(SeType::WingScrew)) {
					PlaySe(SeType::WingScrew);
				}

				//===================
				//ゆるませでの破壊処理
				//===================
				// 緩ませだけでネジを外す。接続したこのフレームに一度だけ発動。
				// 本体(0)と目(最終番号)は破壊対象ではない。
				if (tuning.loosenAutoPeelEnabled &&
					loosen_[part] >= tuning.loosenAutoPeelThreshold) {
					previousGrip_[h] = grip;
					previousGrip_[1 - h] = snap.handGripIndex[1 - h];
					success_ = true;
					resultFrames_ = 60;

					//Effect
					CreatePieceEffect(screwPosition, WHITE, TypePieceEffect::S, TypeDrawEffect::Obj);

					//Se
					PlaySe(SeType::BreakPartsByWing);

					ShakeCamera(kBreakWindScrewShakeCameraPow, kWindScrewShakeGamepadTime);
					StartVibration(kWindScrewShakeGamepadPow, kWindScrewShakeGamepadTime);

					return part;
				}
			}
			previousGrip_[h] = grip;
		}
		return TryYank(snap, fixedCount, partCount, gripPoints, gripPointCount);
	}

	// 長押し中に緩みを蓄積し、離したフレームで満タンのネジだけ外す。
	int UpdateWhileHeld(const ExactPlayerBattle::Snapshot& snap, int fixedCount,
		const Vector2* gripPoints, int gripPointCount, int(&peeled)[2], bool* firstWasYank = nullptr) {
		if (resultFrames_ > 0) --resultFrames_;
		const auto valid = [&](int index)
			{
				const int part = index - fixedCount;
				return part > 0 && part < kMaxParts && part != 9 && gripPoints &&
					index < gripPointCount && gripPoints[index].x < 10000.0f;
			};
		for (int hand = 0; hand < 2; ++hand) {
			const int index = snap.loosenTarget[hand];
			if (!valid(index)) continue;
			const int part = index - fixedCount;

			//ゆるみ度の加算
			const float next = loosen_[part] + snap.loosenDelta[hand] / PeelEditor::Resistance(form_, part);
			loosen_[part] = next >= 0.99999f ? 1.0f : Clamp01(next);
			displayTarget_ = part;

			//Seの再生
			if (!CheckIsPlayingSe(SeType::WingScrew)) {
				PlaySe(SeType::WingScrew);
			}

			//破片の生成
			createPieceTimer.CountUp();
			if (createPieceTimer.IsReady()) {
				createPieceTimer.Reset();
				Vector2 screwPosition = gripPoints[index];
				//CreateFallPieceEffect(screwPosition, 0x76682DFF, TypePieceEffect::XS, TypeDrawEffect::Obj);
				CreatePieceEffect(screwPosition, 0x908144FF, TypePieceEffect::XS, TypeDrawEffect::Obj);
				CreateWindScrewEffect(screwPosition, TypeDrawEffect::Obj);
			}
			//振動処理
			StartVibration(kWindScrewShakeGamepadPow, kWindScrewShakeGamepadTime);

		}
		const int yanked = TryYank(snap, fixedCount, kMaxParts, gripPoints, gripPointCount);
		if (firstWasYank) *firstWasYank = yanked >= 0;
		int count = 0;
		if (yanked >= 0) peeled[count++] = yanked;
		for (int index : snap.releasedGrip) {
			if (count >= 2 || !valid(index)) continue;
			const int part = index - fixedCount;
			if (loosen_[part] < 1.0f || (count > 0 && peeled[0] == part)) continue;
			pendingChainBreak_[part] = false;
			peeled[count++] = part;
			const Vector2 point = gripPoints[index];

			// 緩みはずし(ゆるみ100%で離した):引き剥がしの演出(背景の剥がれ・大きな破片・強い揺れ/SE)は出さず、
			// ネジがポロっと外れて落ちるだけの小さな演出にする
			for (int i = 0; i < 2; i++) {
				CreateFallPieceEffect(point, 0x908144FF, TypePieceEffect::S, TypeDrawEffect::Obj);   // 真下へ落ちる破片
			}
			CreateFallPieceEffect(point, WHITE, TypePieceEffect::M, TypeDrawEffect::Obj);            // ネジ本体
			ShakeCamera(kLoosenDropShakeCameraPow, kLoosenDropShakeGamepadTime);
			StartVibration(kLoosenDropShakeGamepadPow, kLoosenDropShakeGamepadTime);

			PlaySe(SeType::BreakPartsByWing);
			success_ = true;
			resultFrames_ = 60;
		}
		if (count < 2 && yanked < 0) {
			const int chained = ConsumeChainBreak(fixedCount, kMaxParts, gripPoints, gripPointCount);
			if (chained >= 0) peeled[count++] = chained;
		}
		return count;
	}

	float Loosen(int index) const {
		return index >= 0 && index < kMaxParts ? loosen_[index] : 0.0f;
	}

	void SetLoosen(int index, float amount) {
		if (index >= 0 && index < kMaxParts)
			loosen_[index] = Clamp01(amount);
	}

	float RequiredTension(int index) const {
		const float wear = Loosen(index);
		const float full = BossCombatEditor::values.requiredTensionFull;
		const float loose = BossCombatEditor::values.requiredTensionLoose;
		// 第4形態だけ距離条件を緩和。緩み90%以上では最大20pxまで下げる。
		if (form_ == 3) {
			const float high = full * 0.75f;
			const float low = (std::min)(loose * 0.25f, high);
			const float need = (high + (low - high) * wear) * PeelEditor::Resistance(form_, index);
			return wear >= 0.9f ? (std::min)(need, 20.0f) : need;
		}
		return (full - (full - loose) * wear) * PeelEditor::Resistance(form_, index);
	}

	// 形態の復帰時にネジの緩み度を戻す。
	void Tighten(int index, float amount) {
		if (index >= 0 && index < kMaxParts && amount>0.0f)
			loosen_[index] = Clamp01(loosen_[index] - amount);
	}


	int MostLoose(int count, float* loosenValue = nullptr) const {
		int index = -1; float best = 0.0f;
		for (int i = 0;i < count && i < kMaxParts;++i)
			if (loosen_[i] > best) { best = loosen_[i]; index = i; }
		if (loosenValue)*loosenValue = best;
		return index;
	}

	int DisplayTarget() const { return displayTarget_; }
	float LastGap() const { return lastGap_; }
	int ResultFrames() const { return resultFrames_; }
	bool LastSuccess() const { return success_; }
	// HUD: 0=未操作, 1=成功, 2=張力不足
	int LastYankState() const { return resultFrames_ > 0 ? (success_ ? 1 : 2) : 0; }

	void OnPartPeeled(int index) {
		if (index >= 0 && index < kMaxParts) loosen_[index] = 0.0f;
	}

private:
	int ConsumeChainBreak(int fixedCount, int partCount, const Vector2* gripPoints, int gripPointCount) {
		for (int i = 1; i < partCount && i < kMaxParts; ++i) {
			if (pendingChainBreak_[i]) {
				pendingChainBreak_[i] = false;
				// すでに別の要因で破壊済み（座標が無効）ならスキップ
				const int gripIdx = fixedCount + i;
				if (gripIdx >= gripPointCount || !gripPoints || gripPoints[gripIdx].x >= 10000.f) continue;

				Vector2 pos = gripPoints[gripIdx];
				for (int j = 0; j < 2; ++j) {
					CreatePieceEffect(pos, GetPieceColor(), TypePieceEffect::S, TypeDrawEffect::Obj);
				}
				PlaySe(SeType::BreakPartsByWing);

				ShakeCamera(kBreakPeelOffShakeCameraPow, kBreakPeelOffShakeGamepadTime);
				StartVibration(kBreakPeelOffShakeGamepadPow, kBreakPeelOffShakeGamepadTime);

				return i;
			}
		}
		return -1;
	}

	int TryYank(const ExactPlayerBattle::Snapshot& snap, int fixedCount, int partCount,
		const Vector2* gripPoints, int gripPointCount) {
		const int target = snap.yankTarget - fixedCount;



		// プレイヤーからは、古いロープが張って離れたフレームだけ届く。
		if (BossCombatEditor::values.twoGripPeelEnabled
			&& snap.yankTarget >= fixedCount && target > 0 && target < partCount && target != 9 && target < kMaxParts
			&& gripPoints && snap.yankTarget < gripPointCount && gripPoints[snap.yankTarget].x < 10000.f) {
			displayTarget_ = target;
			lastGap_ = snap.yankGap;
			const bool enough = snap.yankGap >= RequiredTension(target);
			success_ = enough;
			resultFrames_ = 60;

			//===================
			//引き剝がしでの破壊処理
			//===================
			if (enough) {
				//Effect生成
				Vector2 screwPosition = gripPoints[snap.yankTarget];
				CreatePeelOffEffect(screwPosition, TypeDrawEffect::Obj);
				CreatePeelOffBackground();
				CreatePieceEffect(screwPosition, GetPieceColor(), TypePieceEffect::L, TypeDrawEffect::Obj);
				for (int i = 0; i < 3; i++) {
					CreatePieceEffect(screwPosition, GetPieceColor(), TypePieceEffect::S, TypeDrawEffect::Obj);
				}

				CreateCircleEffect(screwPosition, kPeelOffShockRadius, 0.05f, RED, TypeDrawEffect::Obj);

				ShakeCamera(kBreakPeelOffShakeCameraPow, kBreakPeelOffShakeGamepadTime);
				StartVibration(kBreakPeelOffShakeGamepadPow, kBreakPeelOffShakeGamepadTime);

				//Se
				PlaySe(SeType::BreakPartsByPeelOff1);
				PlaySe(SeType::BreakPartsByPeelOff2);

#pragma region 衝撃処理

				if (kPeelOffShockSwitch) {
					float radiusSq = kPeelOffShockRadius * kPeelOffShockRadius;

					for (int i = 1; i < partCount && i < kMaxParts; ++i) {
						if (i == target || i == 9) continue; // 破壊対象自身と目(9)は除外

						const int gripIdx = fixedCount + i;
						if (gripIdx >= gripPointCount || gripPoints[gripIdx].x >= 10000.f) continue; // 無効・破壊済みは除外

						const float dx = gripPoints[gripIdx].x - screwPosition.x;
						const float dy = gripPoints[gripIdx].y - screwPosition.y;
						const float distSq = dx * dx + dy * dy;

						if (distSq <= radiusSq) {
							// 距離に応じて減衰させる場合（近いほど大ダメージ、1.0f固定なら均一ダメージ）
							const float falloff = 1.0f - (std::sqrt(distSq) / kPeelOffShockRadius) * 0.5f;
							const float damage = (kPeelOffShockDamage * falloff) / PeelEditor::Resistance(form_, i);

							loosen_[i] = Clamp01(loosen_[i] + damage);

							//Effect

							CreatePieceEffect(screwPosition, GetPieceColor(), TypePieceEffect::S, TypeDrawEffect::Obj);
							//}

							CreatePieceEffect(gripPoints[gripIdx], GetPieceColor(), TypePieceEffect::S, TypeDrawEffect::Obj);
							CreateCircleEffect(gripPoints[gripIdx], kPeelOffShockRadius, 0.05f, RED, TypeDrawEffect::Obj);


							// 緩み切ったら連鎖破壊を予約（閾値は 1.0f または loosenAutoPeelThreshold）
							const float threshold = BossCombatEditor::values.loosenAutoPeelThreshold;
							if (loosen_[i] >= threshold || loosen_[i] >= 1.0f) {
								pendingChainBreak_[i] = true;
							}
							else {
								CreateWindScrewEffect(gripPoints[gripIdx], TypeDrawEffect::UI);
							}
						}
					}
				}

#pragma endregion


				return target;
			}
		}
		return -1;
	}
	int form_ = 0;
	static float Clamp01(float a) { return a < 0 ? 0 : (a > 1 ? 1 : a); }
	float loosen_[kMaxParts] = {};
	int previousGrip_[2] = { -1, -1 };
	int hitCooldown_[kMaxParts] = {};
	int displayTarget_ = -1;
	float lastGap_ = 0.0f;
	int resultFrames_ = 0;
	bool success_ = false;

	bool pendingChainBreak_[kMaxParts] = {};
};

