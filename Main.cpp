#include "DxLib.h"
#include "common.h"

// 各シーンの初期化・終了・更新関数の宣言
// タイトル
void InitTitleScene();
void FinTitleScene();
void UpdateTitleScene();

// 証拠品
void InitEvidenceScene();
void FinEvidenceScene();
void UpdateEvidenceScene();

// メインゲーム
void InitMainScene();
void FinMainGameScene();
void UpdateMainGameScene();

// エンディング
void InitEndingScene();
void FinEndingScene();
void UpdateEndingScene();


int Nowgauge = 30;      // ゲージは初期値30
int Maxgauge = 100;
int selectedCard = 0;
int questionCount = 0;

GameScene currentScene = SCENE_TITLE;	// タイトルからスタート

// メインループ
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
	// 画面描画設定
	ChangeWindowMode(TRUE);
	SetGraphMode(1920, 1080, 0);  // 全体の解像度を統一
	SetUseCharCodeFormat(DX_CHARCODEFORMAT_UTF8);	// 文字コードをUTF-8に設定

	if (DxLib_Init() == -1)return -1;
	SetDrawScreen(DX_SCREEN_BACK);
	SetMouseDispFlag(TRUE);

	// 最初はタイトルシーンの初期化
	InitTitleScene();

	bool evidenceInited = false; // 証拠品シーンの初期化フラグ
	bool mainGameInited = false; // メインゲームの初期化フラグ
	bool endingInited = false;   // エンディングの初期化フラグ

	while (ProcessMessage() == 0 && CheckHitKey(KEY_INPUT_ESCAPE) == 0)
	{
		ClearDrawScreen();

		// 現在のシーンに応じて処理を分岐
		switch (currentScene)
		{
		case SCENE_TITLE:
		case SCENE_FLASH1:
		case SCENE_FLASH2:
		case SCENE_INTRO:
		case SCENE_DIALOGUE:
			UpdateTitleScene();
			break;

		case SCENE_EVIDENCE:
			// 初めて証拠品シーンに入ったときだけ初期化する
			if (!evidenceInited) {
				FinTitleScene();       // タイトルのメモリを解放
				InitEvidenceScene();   // 証拠品シーンを初期化
				evidenceInited = true;
			}
			UpdateEvidenceScene();
			break;

		case SCENE_MAIN:
			if (evidenceInited) {
				FinEvidenceScene();
				evidenceInited = false;
			}
			if (!mainGameInited) {
				InitMainScene();   // メインゲームを初期化
				mainGameInited = true;
			}
			UpdateMainGameScene();
			break;

		case SCENE_ENDING:
			if (mainGameInited) {
				FinMainGameScene();
				mainGameInited = false;
			}
			if (!endingInited) {
				InitEndingScene();
				endingInited = true;
			}
			UpdateEndingScene();

			// エンドロールからタイトルに戻った時のクリーンアップ
			if (currentScene == SCENE_TITLE) {
				FinEndingScene();
				endingInited = false;
				InitTitleScene(); // タイトルを再初期化
			}
			break;

		default:
			break;
		}

		ScreenFlip();
	}

	// 終了時のクリーンアップ
	if (evidenceInited) FinEvidenceScene();
	if (mainGameInited) FinMainGameScene();
	if (endingInited) FinEndingScene();

	DxLib_End();
	return 0;
}