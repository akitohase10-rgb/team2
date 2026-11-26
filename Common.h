#pragma once

// ゲーム全体のシーンを管理する番号
enum GameScene
{
	SCENE_TITLE,	// タイトル
	SCENE_FLASH1,	// フラッシュバック１
	SCENE_FLASH2,	// フラッシュバック2
	SCENE_INTRO,	// 導入
	SCENE_DIALOGUE, // 会話シーン
	SCENE_EVIDENCE,	// 証拠品確認
	SCENE_MAIN,		// メインゲーム
	SCENE_ENDING	// エンディング（一旦一つ　エンディングごとに必要かも）
};

// 現在のシーンを外側から共有・変更できるようにする
extern GameScene currentScene;

// シーンをまたいで共有する変数
extern int questionCount;	// 現在の質問回数
extern int Nowgauge;		// 現在のゲージ数値
extern int selectedCard;	// 選択中の話題カード
extern int Nowgauge0;		// 現在の精神負荷ゲージの割合（初期値30）
extern int Maxgauge;		// 精神負荷ゲージの最大

// リセット関数
inline void ResetGameVariables()
{
	Nowgauge = 30;		// 精神負荷ゲージをリセット
	questionCount = 0;	// 質問回数をリセット
	selectedCard = 0;	// 選択された話題カードをリセット
}
