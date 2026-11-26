#include "httplib.h"
#include <DxLib.h>
#include <string>
#include <atomic>
#include <thread>
#include <chrono>
#include <cstdlib>
#include <ctime>
#include "Common.h"

using namespace std;

// サーバー起動用のプロセス情報
static PROCESS_INFORMATION serverProcess = { 0 };
static wstring savedInputText = L""; // 入力されて未送信のテキストを保持する変数
static atomic<bool> serverReady(false);

// ゲーム内で共有する変数
static wstring responseText = L"スペースキーを押して莉音に話しかけよう";
static bool isSending = false;
 
static float scrollOffsetY = 0.0f;

static float displayGauge = 0.0f;	// ゲージ値（滑らかに動かすための画面表示用）

// 質問回数管理
const static int maxQuestionCount = 10;

// 調査ヒントウィンドウが開いているか（true:開いている、false:閉じている）
static bool isHintWindowOpen = false;

// 画像
static int bgGraph = -1;		// 背景
static int gaugeZero = -1;		// 空ゲージ
static int gaugeMax = -1;		// 満タンゲージ
static int btnGraph = -1;		// 問うボタン
static int card1 = -1;			// 話題カードナイフ
static int card2 = -1;			// 話題カード写真
static int card3 = -1;			// 話題カード鍵
static int card4 = -1;			// 話題カード生徒手帳
static int hintUI = -1;			// 調査ヒントUI
static int hint = -1;			// 調査ヒントウィンドウ

// BGM,SE（音声ハンドルの宣言）
static int bgmHandle = -1;		// BGM
static int seknife = -1;	    // 話題カード（ナイフ）をクリックした時のSE
static int sephoto = -1;		// 話題カード（写真）をクリックした時のSE
static int sekey = -1;	    	// 話題カード（鍵）をクリックした時のSE
static int seplanner = -1;		// 話題カード（生徒手帳）をクリックした時のSE
static int seButtonClick = -1;  //「問う」ボタンをクリックした時のSE
static int seOpenWindow = -1;   // スペースキーで入力欄を開いた時のSE

// 入力判定用前フレーム記憶
static bool prevSpaceKey = false;
static bool prevMouseLeft = false;

// フェードアウト用変数
static bool isFadingOut = false;
static float fadeAlpha = 0.0f;

// 終了待機時のタイマー変数
static bool isWaitingForEnding = false;
static int endingWaitTimer = 0;

// 文字列をdxライブラリ用のワイド文字列（wstring）に変換する関数
static wstring ToWString(const string& str)
{
	if (str.empty())return wstring();
	int size_needed = MultiByteToWideChar(CP_UTF8, 0, &str[0], (int)str.size(), NULL, 0);
	wstring wstrTo(size_needed, 0);
	MultiByteToWideChar(CP_UTF8, 0, &str[0], (int)str.size(), &wstrTo[0], size_needed);
	return wstrTo;
}

// ワイド文字列（wstring）を UTF-8 の string に安全に変換するヘルパー関数
static string WStringToUTF8(const wstring& wstr)
{
	if (wstr.empty()) return string();
	int size_needed = WideCharToMultiByte(CP_UTF8, 0, &wstr[0], (int)wstr.size(), NULL, 0, NULL, NULL);
	string strTo(size_needed, 0);
	WideCharToMultiByte(CP_UTF8, 0, &wstr[0], (int)wstr.size(), &strTo[0], size_needed, NULL, NULL);
	return strTo;
}

// 指定した文字数ごとに自動で改行文字（\n）を挿入する関数
static wstring FormatTextWithWrap(const wstring& src, int maxCharsPerLine)
{
	wstring result = L"";
	int count = 0;
	for (wchar_t ch : src)
	{
		// すでに改行が含まれている場合は文字数カウンターをリセット
		if (ch == L'\n')
		{
			result += ch;
			count = 0;
			continue;
		}

		result += ch;
		count++;

		// 指定文字数に達したら強制的に改行を入れる
		if (count >= maxCharsPerLine)
		{
			result += L'\n';
			count = 0;
		}
	}
	return result;
}

// サーバー起動関数
void StartAI()
{
	thread([]()
		{
			string appPath = "LlmaServer\\llama-server.exe";
			string cmdLine = appPath + " -m Llama-3-ELYZA-JP-8B-q4_k_m.gguf --port 8080 -c 2048";
			STARTUPINFOA si = { sizeof(STARTUPINFOA) };

			CreateProcessA(NULL, (LPSTR)cmdLine.c_str(), NULL, NULL, FALSE, 0, NULL, "LlmaServer", &si, &serverProcess);

			// サーバーが立ち上がるまで待機
			httplib::Client tempCli("localhost", 8080);
			for (int i = 0; i < 30; ++i)
			{
				this_thread::sleep_for(chrono::milliseconds(1000));
				auto res = tempCli.Get("/v1/models");
				if (res && res->status == 200)
				{
					serverReady = true;
					break;
				}
			}
		}).detach();
}

// 簡易的なJSONからcontent(返信テキスト)を抽出する関数
static string ParseJsonContent(const string& jsonStr)
{
	string key = "\"content\":";
	size_t pos = jsonStr.find(key);
	if (pos == string::npos)return jsonStr;	// 見つからなければそのまま返す

	pos += key.length();
	while (pos < jsonStr.length() && (jsonStr[pos] == ' ' || jsonStr[pos] == '\n' || jsonStr[pos] == '\r' || jsonStr[pos] == '\t'))
	{
		pos++;
	}

	if (pos < jsonStr.length() && jsonStr[pos] == '"')
	{
		pos++;
		size_t startPos = pos;
		while (pos < jsonStr.length())
		{
			if (jsonStr[pos] == '\\' && pos + 1 < jsonStr.length()) {
				pos += 2;
				continue;
			}
			if (jsonStr[pos] == '"') break;
			pos++;
		}
		return jsonStr.substr(startPos, pos - startPos);
	}
	return jsonStr;
}

// プレイヤーの入力をワイド文字列に変換して確実に判定する関数
static int AnalyzePlayerTone(const string& userInput)
{
	// string（UTF-8）を wstring に変換
	wstring userInputW = ToWString(userInput);

	// 入力に設定した単語が含まれていたら「威圧」or「共感」と判定
	if (userInputW.find(L"吐け") != wstring::npos ||
		userInputW.find(L"自白") != wstring::npos ||
		userInputW.find(L"お前") != wstring::npos ||
		userInputW.find(L"認めろ") != wstring::npos ||
		userInputW.find(L"嘘をつ") != wstring::npos ||
		userInputW.find(L"言い訳") != wstring::npos ||
		userInputW.find(L"とぼけ") != wstring::npos ||
		userInputW.find(L"殺した") != wstring::npos ||
		userInputW.find(L"言い逃れ") != wstring::npos ||
		userInputW.find(L"ふざけるな") != wstring::npos)
	{
		return 1; // 威圧
	}

	if (userInputW.find(L"一緒") != string::npos ||
		userInputW.find(L"信じて") != wstring::npos ||
		userInputW.find(L"大丈夫") != wstring::npos ||
		userInputW.find(L"落ち着") != wstring::npos ||
		userInputW.find(L"怖がら") != wstring::npos ||
		userInputW.find(L"ごめん") != wstring::npos ||
		userInputW.find(L"すまない") != wstring::npos)
	{
		return 3; // 共感
	}

	// どちらにも当てはまらなかったら「冷静」と判定
	return 2; // 冷静
}

// AIへメッセージを送信する関数
static void SendToAI(const string& userInput, int selectedCard, int currentGauge, int playerTone, int& outGaugeChange)
{
	isSending = true;
	responseText = L"莉音が考えています...";

	string safeInput = userInput;
	for (char c : userInput) {
		if (c != '"' && c != '\\' && c != '\n' && c != '\r') {
			safeInput += c;
		}
		else {
			safeInput += ' ';
		}
	}

	if (safeInput.empty()) safeInput = "…？";

	// カードごとの基本変動 ＆ トーン補正の計算
	int baseChange = 0;
	int toneChange = 0;
	wstring tonePromptW = L"";


	// 破られた写真（card == 2）の場合
	if (selectedCard == 2)
	{
		if (playerTone == 1) {
			// 威圧的な口調の場合：＋15%
			baseChange = 0;
			toneChange = 15;
		}
		else if (playerTone == 3) {
			// 共感的な口調の場合：－15%
			baseChange = 0;
			toneChange = -15;
		}
		else if (playerTone == 2) {
			// 冷静な口調の場合 : 確率で決まる
			baseChange = 0;
			if (rand() % 2 == 0) {
				toneChange = 15;
			}
			else {
				toneChange = -15;
			}
		}
	}
	else
	{
		// その他のカード（ナイフ、鍵、手帳）の通常の変動計算
		if (selectedCard == 1) baseChange = 20 + (rand() % 6);       // ナイフ: +20% ～ +25%
		else if (selectedCard == 3) baseChange = -(10 + (rand() % 6));  // 鍵: -10% ～ -15%
		else if (selectedCard == 4) baseChange = 10 + (rand() % 6);   // 手帳: +10% ～ +15%

		if (playerTone == 1) {
			// 威圧：＋10% ～ ＋15% 増加
			toneChange = 10 + (rand() % 6);
			tonePromptW = L"プレイヤーは威圧的な口調で激しく詰め寄っています。莉音は恐怖とパニックを大きく増幅させています。";
		}
		else if (playerTone == 2) {
			// 冷静：－5% ～ －10% 減少
			toneChange = -(5 + (rand() % 6));
			tonePromptW = L"プレイヤーは冷静で論理的な口調で追及しています。莉音は少し冷静さを取り戻し、警戒しています。";
		}
		else if (playerTone == 3) {
			// 共感：－10% ～ －15% 減少
			toneChange = -(10 + (rand() % 6));
			tonePromptW = L"プレイヤーは共感的で優しい口調で語りかけています。莉音は警戒心を少し解き、戸惑っています。";
		}
	}
	// 最終的なゲージ変動量を算出
	outGaugeChange = baseChange + toneChange;

	// 選択された話題カードをテキスト化してAIに教える
	wstring cardName = L"なし";
	wstring cardContext = L"";
	if (selectedCard == 1)
	{
		cardName = L"血の付いたナイフ";
		cardContext = L"プレイヤーから証拠品、「血の付いたナイフ」を突きつけられています。被害者が倒れていた部屋であなたが握りしめていた、刃先に血痕のついたナイフです。";
	}
	else if (selectedCard == 2)
	{
		cardName = L"破られた写真";
		cardContext = L"プレイヤーから証拠品、「破られた写真」を突きつけられています。あなたと被害者の2人が笑顔で写っている写真です。中央から引き裂かれています。";
	}
	else if (selectedCard == 3)
	{
		cardName = L"古びた鍵";
		cardContext = L"プレイヤーから証拠品、「古びた鍵」を突きつけられています。被害者のポケットに残っていた鍵でどこの鍵かは不明です。";
	}
	else if (selectedCard == 4)
	{
		cardName = L"生徒手帳";
		cardContext = L"プレイヤーから証拠品、「生徒手帳」を突きつけられています。被害者のポケットから見つかった生徒手帳。「一ノ瀬莉音」の顔写真と身元が書かれています。";
	}

	// ゲージの数値ごとの状態、口調の設定
	wstring gaugeStatePrompt = L"";
	if (Nowgauge >= 1 && Nowgauge <= 59)
	{
		gaugeStatePrompt = L"数値が低いほど正気に近づいて冷静になっていきます。警戒心が強く頑なです。「私は殺していない」「何も覚えていない」のように質問に対して冷たい口調で冷静に返してください。";
	}
	else if (Nowgauge >= 60 && Nowgauge <= 99)
	{
		gaugeStatePrompt = L"心理的プレッシャーと罪悪感で激しく揺らいでいる状態です。数値が高いほど動揺していき、発言に自信がなくなっていきます。「そんな…違う、私は…」「でも…記憶が…」のように精神的に追い詰められて怯えた口調で返してください";
	}
	else
	{
		// 0％と100％は即ゲームオーバーでシーンを切り替えるので特に設定はしない
	}
	// システムプロンプト（莉音の人格、口調等の設定）
	wstring systemPrompt = L"あなたはゲームの登場人物『一ノ瀬莉音（いちのせ りおん）』(17歳の少女)です。親友を殺害した容疑をかけられていますがショックで記憶を失っています。自分を「一ノ瀬莉音」だと思い込み、なりきっています。一人称は「私」です。"
		+ gaugeStatePrompt
		+ L"プレイヤーからの追及と提示された証拠（" + cardContext + L"）に対し、その設定に合わせたセリフを2〜4文程度で返してください。";

	// wstring を安全に UTF-8 の string に変換
	string systemPromptUTF8 = WStringToUTF8(systemPrompt);

	string jsonPayload = "{\n"
		" \"model\":\"Llama-3-ELYZA-JP-8B-q4_k_m.gguf\",\n"
		" \"messages\": [\n"
		"    { \"role\": \"system\", \"content\": \"" + systemPromptUTF8 + "\" },\n"
		"    { \"role\": \"user\", \"content\": \"" + safeInput + "\" }\n"
		"  ]\n"
		"}";

	thread([jsonPayload]()
		{
			httplib::Client cli("localhost", 8080);
			auto res = cli.Post("/v1/chat/completions", jsonPayload, "application/json");

			if (res && res->status == 200)
			{
				// AIからの返答(string)を ToWString で変換して格納
				string rawReply = ParseJsonContent(res->body);
				responseText = ToWString(rawReply);
			}
			else
			{
				responseText = L"通信エラーが発生しました";
			}
			isSending = false;
		}).detach();
}

// 初期化関数
void InitMainScene()
{
	// 画像読み込み
	bgGraph = LoadGraph(L"共有\\メインゲーム画面\\取り調べ.png");			// 背景
	gaugeZero = LoadGraph(L"共有\\メインゲーム画面\\精神負荷ゲージ02.png");	// ゲージゼロ
	gaugeMax = LoadGraph(L"共有\\メインゲーム画面\\精神負荷ゲージ01.png");	// ゲージ満タン
	btnGraph = LoadGraph(L"共有\\メインゲーム画面\\問うボタン.png");		// 問うボタン
	card1 = LoadGraph(L"共有\\メインゲーム画面\\話題カードナイフ.png");		// 話題カードナイフ
	card2 = LoadGraph(L"共有\\メインゲーム画面\\話題カード写真.png");		// 話題カード破られた写真
	card3 = LoadGraph(L"共有\\メインゲーム画面\\話題カード古びた鍵.png");	// 話題カード古びた鍵
	card4 = LoadGraph(L"共有\\メインゲーム画面\\話題カード生徒手帳.png");	// 話題カード生徒手帳
	hintUI = LoadGraph(L"共有\\メインゲーム画面\\調査ヒントUI.png");		// 調査ヒントUI
	hint = LoadGraph(L"共有\\メインゲーム画面\\調査ヒントウィンドウ.png");	// 調査ヒントウィンドウ

	// BGM,SE読み込み
	bgmHandle = LoadSoundMem(L"共有\\白昼夢BGM\\推理してそうなBGM3.mp3"); // BGM
	seknife = LoadSoundMem(L"共有\\白昼夢SE\\効果音　ナイフ.mp3");	      // ナイフSE
	sephoto = LoadSoundMem(L"共有\\白昼夢SE\\効果音　破れた写真.mp3");    // 写真SE
	sekey = LoadSoundMem(L"共有\\白昼夢SE\\効果音　鍵.mp3");			  // 鍵SE
	seplanner = LoadSoundMem(L"共有\\白昼夢SE\\効果音　生徒手帳.mp3");    // 手帳SE
	seButtonClick = LoadSoundMem(L"共有\\白昼夢SE\\クリック効果音.mp3");  // 「問う」ボタンSE

	PlaySoundMem(bgmHandle, DX_PLAYTYPE_LOOP);
	StartAI();

	questionCount = 0;
	scrollOffsetY = 0.0f;
	displayGauge = (float)Nowgauge;
	isHintWindowOpen = false;
	isFadingOut = false; 
	fadeAlpha = 0.0f;  
	selectedCard = 0;
	responseText = L"スペースキーを押して莉音に話しかけよう";
	savedInputText = L"";
	isWaitingForEnding = false;
	endingWaitTimer = 0;
}

// 終了時解放関数
void FinMainGameScene()
{
	DeleteSoundMem(bgmHandle);
	DeleteSoundMem(seknife);
	DeleteSoundMem(sephoto);
	DeleteSoundMem(seplanner);
	DeleteSoundMem(seButtonClick);

	DeleteGraph(bgGraph);
	DeleteGraph(gaugeZero);
	DeleteGraph(gaugeMax);
	DeleteGraph(btnGraph);
	DeleteGraph(card1);
	DeleteGraph(card2);
	DeleteGraph(card3);
	DeleteGraph(card4);
	DeleteGraph(hintUI);
	DeleteGraph(hint);
}

// Main.cppから毎フレーム呼ばれるメイン関数
void UpdateMainGameScene()
{
	DrawExtendGraph(0, 0, 1920, 1080, bgGraph, TRUE);

	bool currentSpaceKey = (CheckHitKey(KEY_INPUT_SPACE) == 1);
	int mouseX, mouseY;
	GetMousePoint(&mouseX, &mouseY);
	bool currentMouseLeft = ((GetMouseInput() & MOUSE_INPUT_LEFT) != 0);

	// 調査ヒントボタンのクリック判定
	int hintBtnX1 = 200, hintBtnY1 = 260, hintBtnX2 = 380, hintBtnY2 = 330; // 調査ヒントの文字・ボタン周辺の範囲
	bool isHintBtnHover = (mouseX >= hintBtnX1 && mouseX <= hintBtnX2 && mouseY >= hintBtnY1 && mouseY <= hintBtnY2);

	if (currentMouseLeft && !prevMouseLeft)
	{
		if (!isHintWindowOpen)
		{
			// 調査ヒントボタンが押されたらウィンドウを開く
			if (isHintBtnHover)
			{
				PlaySoundMem(seButtonClick, DX_PLAYTYPE_BACK, TRUE);
				isHintWindowOpen = true;
				prevMouseLeft = currentMouseLeft;
				return;
			}
		}
	}

	// 調査ヒントウィンドウが開いている場合の処理
	if (isHintWindowOpen)
	{
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, 128);
		DrawBox(0, 0, 1920, 1080, GetColor(0, 0, 0), TRUE);
		SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);

		// 調査ヒントウィンドウ画像の描画
		if (hint != -1)
		{
			DrawExtendGraph(280, 100, 1680, 980, hint ,TRUE);
		}

		// ウィンドウ内のテキスト描画
		int white = GetColor(255, 255, 255);
		int red = GetColor(220, 50, 50);

		SetFontSize(36);
		DrawString(450, 170, L"調査ヒント", white);
		SetFontSize(34);

		// ■目標
		DrawString(420, 250, L"■目標", white);
		DrawString(440, 295, L"あなたはこの事件の真犯人です。", white);
		DrawString(440, 335, L"記憶喪失の少女を巧みに誘導し、彼女が親友を殺したという", white);
		DrawString(440, 375, L"「偽りの記憶」を植え付けろ。", white);

		// ■手順(操作方法)
		DrawString(420, 450, L"■手順(操作方法)", white);

		int line1_x = 440;
		int line1_y = 495;
		DrawString(line1_x, line1_y, L"画面右側に表示されている「", white);
		line1_x += GetDrawStringWidth(L"画面右側に表示されている「", -1); // 描画した分の幅を取得してカーソルを右へ進める
		DrawString(line1_x, line1_y, L"話題カード", red); // ここだけ赤色にする
		line1_x += GetDrawStringWidth(L"話題カード", -1);

		DrawString(line1_x, line1_y, L"」群から話題を選択し、", white);
		DrawString(440, 535, L"画面下のテキスト入力エリアに具体的な質問を入力しよう。", white);

		// ■精神負荷
		DrawString(420, 610, L"■精神負荷", white);
		DrawString(440, 655, L"質問内容に応じて上昇下降する。", white);

		SetFontSize(20);
		DrawString(1250, 860, L"▼ 画面をクリックして閉じる", white);
		SetFontSize(16);

		if (currentMouseLeft && !prevMouseLeft)
		{
			PlaySoundMem(seButtonClick, DX_PLAYTYPE_BACK, TRUE); 
			isHintWindowOpen = false;
		}
		prevMouseLeft = currentMouseLeft;
		return; // ウィンドウが開いている間はゲーム処理をストップする
	}

	// マウスの状態の取得
	int wheelVal = GetMouseWheelRotVol();	// 回した量を取得
	scrollOffsetY -= wheelVal * 30.0f;		// 1回回るごとに30ピクセル移動

	//　スクロールの移動制限
	float maxScrollY = 320.0f;
	if (scrollOffsetY < 0.0f)scrollOffsetY = 0.0f;
	if (scrollOffsetY > maxScrollY)scrollOffsetY = maxScrollY;

	SetFontSize(28);
	DrawString(1500, 80, L"【 話題カード 】", GetColor(255, 255, 255));
	DrawExtendGraph(0, -10, 1520, 880, hintUI, TRUE);

	SetFontSize(36);
	DrawString(170, 280, L"調査ヒント", GetColor(255, 255, 255));
	SetFontSize(16); // サイズを戻す

	// カードが表示されるエリアだけを描画対象にする(はみ出たら隠す)
	SetDrawArea(1400, 130, 1880, 780);

	// スクロールオフセットを反映してカードを縦に並べて描画
	int startX = 1420;
	int startY = 150 - (int)scrollOffsetY;
	int cardHeight = 180; // 1枚あたりの高さ
	int cardWidth = 400;  // 1枚あたりの横幅
	int cardInterval = 230; // カードの間隔

	// 話題カードのクリック判定
	if (currentMouseLeft && !prevMouseLeft)
	{
		for (int i = 0; i < 4; i++)
		{
			int cX1 = startX;
			int cY1 = startY + cardInterval * i;
			int cX2 = startX + cardWidth;
			int cY2 = startY + cardInterval * i + cardHeight;

			// マウスクリック位置がカードの範囲内か（かつ表示エリア内）
			if (mouseX >= cX1 && mouseX <= cX2 && mouseY >= cY1 && mouseY <= cY2)
			{
				if (mouseY >= 130 && mouseY <= 780)
				{
					selectedCard = i + 1; // 1:ナイフ, 2:写真, 3:鍵, 4:生徒手帳

					//画像ごとにSEを再生
					if (i == 0)
					{
						PlaySoundMem(seknife, DX_PLAYTYPE_BACK, TRUE);
					}
					else if (i == 1)
					{
						PlaySoundMem(sephoto, DX_PLAYTYPE_BACK, TRUE);
					}
					else if (i == 2)
					{
						PlaySoundMem(sekey, DX_PLAYTYPE_BACK, TRUE);
					}
					else if (i == 3)
					{
						PlaySoundMem(seplanner, DX_PLAYTYPE_BACK, TRUE);
					}
				}
			}
		}
	}

	// カード1：ナイフ
	DrawExtendGraph(startX, startY + cardInterval * 0, startX + cardWidth, startY + cardInterval * 0 + cardHeight, card1, TRUE);

	// カード2：写真
	DrawExtendGraph(startX, startY + cardInterval * 1, startX + cardWidth, startY + cardInterval * 1 + cardHeight, card2, TRUE);

	// カード3：鍵
	DrawExtendGraph(startX, startY + cardInterval * 2, startX + cardWidth, startY + cardInterval * 2 + cardHeight, card3, TRUE);

	// カード4：生徒手帳
	DrawExtendGraph(startX, startY + cardInterval * 3, startX + cardWidth, startY + cardInterval * 3 + cardHeight, card4, TRUE);

	// 描画エリアを画面全体に戻す
	SetDrawArea(0, 0, 1920, 1080);

	// スクロールバーの描画
	int barX = 1895;
	int barY = 130;
	int barHeight = 650;
	// 背景の溝
	DrawBox(barX, barY, barX + 10, barY + barHeight, GetColor(50, 50, 50), TRUE);

	// つまみの位置をスクロール量に応じて計算
	int thumbHeight = 150; // つまみの高さ
	int thumbY = barY + (int)((barHeight - thumbHeight) * (scrollOffsetY / maxScrollY));
	DrawBox(barX, thumbY, barX + 10, thumbY + thumbHeight, GetColor(200, 200, 200), TRUE);

	// 画面中央上部のテキスト表示
	SetFontSize(32);
	if (selectedCard == 0)
	{
		// 何も選択されていない時
		DrawString(750, 40, L"提示する話題を選択してください", GetColor(255, 255, 255));
	}
	else if (selectedCard == 1)
	{
		DrawString(820, 40, L"血のついたナイフ", GetColor(255, 255, 255));
	}
	else if (selectedCard == 2)
	{
		DrawString(840, 40, L"破られた写真", GetColor(255, 255, 255));
	}
	else if (selectedCard == 3)
	{
		DrawString(860, 40, L"古びた鍵", GetColor(255, 255, 255));
	}
	else if (selectedCard == 4)
	{
		DrawString(860, 40, L"生徒手帳", GetColor(255, 255, 255));
	}

	SetFontSize(32);
	DrawFormatString(890, 75, GetColor(255, 0, 0), L"質問回数: %d / %d", questionCount, maxQuestionCount);
	SetFontSize(16); // デフォルトサイズに戻す

	// ゲージを滑らかにさせるために少しずつ数値を動かしていく
	float diff = (float)Nowgauge - displayGauge;
	displayGauge += diff * 0.1f;

	// ほぼ同じになったらまとめる
	if (abs(diff) < 0.1f)
	{
		displayGauge = (float)Nowgauge;
	}

	//  ゲージの描画処理
	int gaugeX = 30;	  // ゲージ画像の表示位置（横）
	int gaugeY = 100;	  // ゲージ画像の表示位置（縦）
	int baseWidth = 620;  // ゲージ画像の表示したい横幅
	int baseHeight = 100; // ゲージ画像の表示したい高さ

	// ゲージ周辺のテキスト表示
	SetFontSize(40);
	DrawFormatString(gaugeX, gaugeY - 45, GetColor(255, 0, 0), L"精神負荷：%d%%", Nowgauge);
	SetFontSize(16);
	DrawString(gaugeX, gaugeY + baseHeight + 5, L"※100%で精神崩壊（GAME OVER）", GetColor(200, 200, 200));

	// 空のゲージ(gaugeZero)を描画
	DrawExtendGraph(gaugeX, gaugeY, gaugeX + baseWidth, gaugeY + baseHeight, gaugeZero, TRUE);

	// ゲージの割合（0.0 ～ 1.0）を計算
	float rate = displayGauge/100.0f;
	if (rate < 0.0f) rate = 0.0f;
	if (rate > 1.0f) rate = 1.0f;

	// gaugeZeroの上に満タンのゲージ（gaugeMax）を重ねて描画
	if (Nowgauge > 0)
	{
		int srcFullWidth = 1254; // 精神負荷ゲージの元々の横幅サイズ
		int srcFullHeight = 203; // 精神負荷ゲージの元々の縦幅サイズ

		// 割合に応じた「画面上の描画幅」と「切り取る元の幅」を計算
		int currentDrawWidth = (int)(baseWidth * rate);
		int currentSrcWidth = (int)(srcFullWidth * rate);

		DrawRectExtendGraph(
			gaugeX, gaugeY,								    // 画面上の描画開始位置 (X, Y)
			gaugeX + currentDrawWidth, gaugeY + baseHeight, // 画面上の描画終了位置 (X+幅, Y+高さ)
			0, 0,									        // 画像の切り出し元位置 (左上 0, 0)
			currentSrcWidth, srcFullHeight,				    // 切り出す元の幅と高さ
			gaugeMax, TRUE
		);
	}

	// 共通の送信（問う）処理を行う関数
	auto ExecuteSubmit = [&]()
	{
		if (selectedCard == 0)
		{
			responseText = L"まずは右側から「提示する話題」を選択してください。";
		}
		else if (!savedInputText.empty())
		{
			// wstring から string (UTF-8) への変換
			int size_needed = WideCharToMultiByte(CP_UTF8, 0, &savedInputText[0], (int)savedInputText.size(), NULL, 0, NULL, NULL);
			string userInput(size_needed, 0);
			WideCharToMultiByte(CP_UTF8, 0, &savedInputText[0], (int)savedInputText.size(), &userInput[0], size_needed, NULL, NULL);

			// AIにプレイヤーの口調（威圧・冷静・共感）を判定してもらう
			int detectedTone = AnalyzePlayerTone(userInput);

			// 判定されたトーンと現在のゲージをもとに、変動量計算とAIの返答を行う
			int gaugeChange = 0;
			SendToAI(userInput, selectedCard, Nowgauge, detectedTone, gaugeChange);

			// ゲージに反映（0% ～ 100% の範囲に収める）
			Nowgauge += gaugeChange;
			if (Nowgauge > 100) Nowgauge = 100;
			if (Nowgauge < 0)   Nowgauge = 0;

			// 質問回数を加算
			if (questionCount < maxQuestionCount)
			{
				questionCount++;
			}

			savedInputText.clear();
		}
		else
		{
			responseText = L"まずは[Space]キーを押して質問を入力してください。";
		}
	};

	static bool prevEnterKey = false;

	// Spaceキーが押されたら入力開始 ＆ Enterで確定
	if (currentSpaceKey && !prevSpaceKey && !isSending)
	{
		if (!serverReady) {
			responseText = L"AIサーバー起動中です。もう少しお待ちください...";
		}
		else {
			DrawBox(200, 800, 1600, 1020, GetColor(0, 0, 0), TRUE);
			DrawBox(200, 800, 1600, 1020, GetColor(200, 200, 255), FALSE);
			DrawString(220, 820, L"--- 莉音への質問を入力してEnterキーを押してください ---", GetColor(255, 255, 255));
			ScreenFlip();

			wchar_t inputBuf[256] = { 0 };
			int inputResult = KeyInputString(250, 850, 256, inputBuf, FALSE);

			if (inputResult == 1 && wcslen(inputBuf) > 0)
			{
				// Enterで確定された文字列を一時保存（まだ送信しない）
				savedInputText = inputBuf;

				// 確定のEnterが貫通して送信してしまうのを防ぐ
				prevEnterKey = true;
			}
		}
	}
	prevSpaceKey = currentSpaceKey;

	// 下書きにある状態でさらにEnterキーが押されたら送信
	bool currentEnterKey = (CheckHitKey(KEY_INPUT_RETURN) == 1);
	if (currentEnterKey && !prevEnterKey && !isSending && !savedInputText.empty())
	{
		ExecuteSubmit();
	}
	prevEnterKey = currentEnterKey;

	// 問うボタンの判定
	int btnX1 = 1580, btnY1 = 900, btnX2 = 1850, btnY2 = 1050;
	bool isHover = (mouseX >= btnX1 && mouseX <= btnX2 && mouseY >= btnY1 && mouseY <= btnY2);

	if (currentMouseLeft && !prevMouseLeft && !isSending)
	{
		if (isHover)
		{
			PlaySoundMem(seButtonClick, DX_PLAYTYPE_BACK, TRUE);

			// 「問う」ボタンを押したときの送信
			ExecuteSubmit();
		}
	}

	prevMouseLeft = currentMouseLeft;

	//　画面描画
	DrawBox(200, 800, 1600, 1020, GetColor(0, 0, 0), TRUE);
	DrawBox(200, 800, 1600, 1020, GetColor(200, 200, 255), FALSE);

	if (!serverReady)
	{
		DrawString(220, 820, L"AIサーバーを起動中です... (初回は少し時間がかかります)", GetColor(255, 255, 0));
	}
	else
	{
		DrawString(220, 820, L"【 莉音の返答 】", GetColor(255, 255, 255));

		// 枠からはみ出さないように折り返す
		wstring wrappedText = FormatTextWithWrap(responseText, 75);
		DrawString(220, 850, wrappedText.c_str(), GetColor(0, 255, 128));

		// 入力済みでまだ送信していないテキストがある場合に画面に分かりやすく表示する
		if (!savedInputText.empty())
		{
			wstring previewMsg = L"入力済み: " + savedInputText;
			DrawString(220, 930, previewMsg.c_str(), GetColor(255, 255, 128));
		}

	}

	// 問うボタンの描画
	if (btnGraph != -1)
	{
		DrawExtendGraph(btnX1, btnY1, btnX2, btnY2, btnGraph, TRUE);
	}
	else
	{
		// 画像が読み込めなかった時用のボタン（デバック用）
		unsigned int btnColor = isHover ? GetColor(100, 150, 255) : GetColor(60, 80, 160);
		DrawBox(btnX1, btnY1, btnX2, btnY2, btnColor, TRUE);
		DrawBox(btnX1, btnY1, btnX2, btnY2, GetColor(255, 255, 255), FALSE); // 枠線
		DrawString(btnX1 + 45, btnY1 + 25, L"問う", GetColor(255, 255, 255));
	}


	// 操作説明
	DrawString(220, 980, L"[Space] 質問を入力する   [ESC] ゲーム終了", GetColor(200, 200, 200));

	// まだフェードアウト待ちに入っていない＆AIの返信中でない場合に条件チェック
	if (!isWaitingForEnding && !isFadingOut && !isSending)
	{
		// 終了条件
		if (Nowgauge <= 0 || Nowgauge >= 100 || questionCount >= maxQuestionCount)
		{
			// 条件を満たしたら待機モードに入る
			isWaitingForEnding = true;
			endingWaitTimer = 0;
		}
	}

	// 待機モード中の処理（AIの返信を表示したまま5秒待つ）
	if (isWaitingForEnding)
	{
		endingWaitTimer++;

		if (endingWaitTimer >= 300)
		{
			isWaitingForEnding = false;
			isFadingOut = true; // 5秒経ったらフェードアウト開始へ
		}
	}

	// フェードアウト演出の処理
	if (isFadingOut)
	{
		fadeAlpha += 5.0f; // 暗転するスピード
		if (fadeAlpha >= 255.0f)
		{
			fadeAlpha = 255.0f;
			currentScene = SCENE_ENDING; //暗転してからエンディングに移行
		}
	}

	// 画面の暗転
	if (fadeAlpha > 0.0f)
	{
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, (int)fadeAlpha);
		DrawBox(0, 0, 1920, 1080, GetColor(0, 0, 0), TRUE);
		SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
	}
}
