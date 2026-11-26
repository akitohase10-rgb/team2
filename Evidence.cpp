#include "DxLib.h"
#include <tchar.h>
#include "Common.h"

static const int SCREEN_W = 1920;
static const int SCREEN_H = 1080;

// 画面状態
enum ScreenState
{
	SELECT_SCREEN,	// 証拠品セレクト画面
	DETAIL_SCREEN	// カード詳細画面
};

struct CardData
{
	int image;
	const TCHAR* name;
	const TCHAR* detail;
};

static CardData cards[4] =
{
	{
		-1,
		_T("血の付いたナイフ"),
		_T("親友が倒れていた密室で、莉音が \n握りしめていた刃物。刃先には血 \n痕が残されている")
	},
	{
		-1,
		_T("生徒手帳"),
		_T("被害者のポケットから見つかった \n生徒手帳。 \n「一ノ瀬莉音」の顔写真と身元が \n書かれている")
	},
	{
		-1,
		_T("古びた鍵"),
		_T("親友のポケットに残されていた、 \n用途不明の鍵。どこの鍵なのか模 \n索が必要か。")
	},
	{
		-1,
		_T("破られた写真"),
		_T("現場で落ちていた、笑顔の二人が \n写る写真。中央から引き裂かれて \nいる。")
	}
};
static int backgroundImage = -1;
static ScreenState subState = SELECT_SCREEN;
static int selectedCard = -1;
static int clickSE = -1;
static int previousMouse = 0;

// マウス接触判定用
static bool IsMouseClicked(int mx, int my, int x, int y, int w, int h)
{
	return mx >= x && mx < x + w && my >= y && my < y + h;
}

// 詳細テキスト描画用
void DrawDetailText(const TCHAR* text, int x, int y)
{
	const int FONT_SIZE = 55;
	const int LINE_HEIGHT = 70;

	SetFontSize(FONT_SIZE);

	TCHAR line[512];
	int lineIndex = 0;
	int drawY = y;

	for (int i = 0; ; i++)
	{
		TCHAR c = text[i];

		if (c == _T('\0') || c == _T('\n'))
		{
			line[lineIndex] = _T('\0');

			DrawString(
				x, drawY,
				line,
				GetColor(255, 255, 255)
			);

			lineIndex = 0;
			drawY += LINE_HEIGHT;

			if (c == _T('\0'))
				break;

			continue;
		}

		if (lineIndex >= 510)
			break;

		line[lineIndex++] = c;
		line[lineIndex] = _T('\0');
	}

	SetFontSize(20);
}

// 初期化関数
void InitEvidenceScene()
{
	backgroundImage = LoadGraph(_T("共有\\証拠\\尋問室(証拠確認).png"));
	cards[0].image = LoadGraph(_T("共有\\証拠\\血の付いたナイフ.png"));
	cards[1].image = LoadGraph(_T("共有\\証拠\\生徒手帳の証拠ファイル.png"));
	cards[2].image = LoadGraph(_T("共有\\証拠\\錆びた鍵.png"));
	cards[3].image = LoadGraph(_T("共有\\証拠\\破れた写真.png"));
	clickSE = LoadSoundMem(_T("共有\\白昼夢SE\\クリック効果音.mp3"));

	subState = SELECT_SCREEN;
	selectedCard = -1;
	previousMouse = GetMouseInput();
}

// 終了時解放
void FinEvidenceScene()
{
	if (backgroundImage != -1)
	{
		DeleteGraph(backgroundImage);
		backgroundImage = -1;
	}

	for (int i = 0; i < 4; i++)
	{
		if (cards[i].image != -1){
			DeleteGraph(cards[i].image);
			cards[i].image = -1;
		}
	}

	if (clickSE != -1)
	{
		DeleteSoundMem(clickSE);
		clickSE = -1;
	}
}

// 証拠品選択画面の描画
void DrawSelectScreen()
{
	DrawExtendGraph(
		0, 0,
		SCREEN_W, SCREEN_H,
		backgroundImage,
		TRUE);

	// カードの配置座標
	int cardX[4] = { 450, 700, 950, 1200 };
	int cardY[4] = { 400, 400, 400, 400 };

	const int CARD_W = 220;
	const int CARD_H = 300;

	for (int i = 0; i < 4; i++)
	{
		DrawExtendGraph(
			cardX[i], cardY[i],
			cardX[i] + CARD_W,
			cardY[i] + CARD_H,
			cards[i].image,
			TRUE
		);
	}

	// 取り調べ開始ボタンの枠
	DrawBox(
		1480, 880,
		1870, 970,
		GetColor(0, 0, 0),
		TRUE
	);

	// 白い枠線
	DrawBox(
		1480, 880,
		1870, 970,
		GetColor(255, 255, 255),
		FALSE
	);

	// ボタンの文字
	SetFontSize(60);

	DrawString(
		1500, 900,
		_T("取り調べ開始"),
		GetColor(255, 255, 255)
	);

	SetFontSize(20);
}

// カード詳細画面の描画
void DrawDetailScreen()
{
	DrawExtendGraph(
		0, 0,
		SCREEN_W, SCREEN_H,
		backgroundImage,
		TRUE
	);

	CardData& card = cards[selectedCard];


	// 左側の大きな証拠画像
	DrawExtendGraph(
		100, 150,
		650, 930,
		card.image,
		TRUE
	);

	// 詳細タイトル
	SetFontSize(56);

	DrawString(
		850, 150,
		_T("カード詳細"),
		GetColor(255, 255, 255)
	);

	// 詳細表示枠
	DrawBox(
		700, 280,
		1650, 720,
		GetColor(0, 0, 0),
		TRUE
	);

	DrawBox(
		700, 280,
		1650, 720,
		GetColor(255, 255, 255),
		FALSE
	);

	// カード名
	SetFontSize(44);

	DrawString(
		750, 320,
		card.name,
		GetColor(255, 255, 255)
	);

	// 詳細説明
	SetFontSize(55);

	DrawDetailText(
		card.detail,
		750, 400
	);

	// 右下の戻る矢印
	DrawTriangle(
		1780, 900,
		1850, 935,
		1780, 970,
		GetColor(255, 255, 255),
		TRUE
	);

	SetFontSize(20);
}

// Main.cppから毎フレーム呼ばれるメイン関数
void UpdateEvidenceScene()
{
	int mx, my;
	int mouse = GetMouseInput();
	GetMousePoint(&mx, &my);

	bool clicked = (mouse & MOUSE_INPUT_LEFT) && !(previousMouse & MOUSE_INPUT_LEFT);
	previousMouse = mouse;

	if (clicked)
	{
		if (subState == SELECT_SCREEN)
		{
			int cardX[4] = { 450, 700, 950, 1200 };
			int cardY[4] = { 400, 400, 400, 400 };

			bool cardSelected = false;

			for (int i = 0; i < 4; i++)
			{
				if (IsMouseClicked(mx, my, cardX[i], cardY[i], 220, 300))
				{
					PlaySoundMem(clickSE, DX_PLAYTYPE_BACK);
					selectedCard = i;
					subState = DETAIL_SCREEN;
					cardSelected = true;
					break;
				}
			}

			// 「取り調べ開始」ボタンが押されたとき
			if (!cardSelected && IsMouseClicked(mx, my, 1480, 880, 390, 90))
			{
				PlaySoundMem(clickSE, DX_PLAYTYPE_BACK);

				// メインゲームへシーンを切り替える
				currentScene = SCENE_MAIN;
			}
		}
		else if (subState == DETAIL_SCREEN)
		{
			// 戻る矢印が押されたらセレクト画面に戻る
			if (IsMouseClicked(mx, my, 1770, 890, 90, 90))
			{
				PlaySoundMem(clickSE, DX_PLAYTYPE_BACK);
				subState = SELECT_SCREEN;
				selectedCard = -1;
			}
		}
	}

	// 描画の切り替え
	if (subState == SELECT_SCREEN)
	{
		DrawSelectScreen();
	}
	else if (subState == DETAIL_SCREEN)
	{
		DrawDetailScreen();
	}
}

