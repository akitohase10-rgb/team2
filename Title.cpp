#include "DxLib.h"
#include "Common.h"
#include <cstring>

// 画面サイズ
static const int SCREEN_WIDTH = 1920;
static const int SCREEN_HEIGHT = 1080;

// =================================
// タイトル画面の画像・音声ハンドル
// =================================
static int bgGraph = -1;       // 背景画像
static int logoGraph = -1;     // ロゴ画像
static int startGraph = -1;    // STARTボタン
static int exitGraph = -1;     // EXITボタン
static int cursorGraph = -1;   // 選択カーソル画像
static int titleBGM = -1;      // タイトル画面のBGM

// =========================
// 導入用画像・音声ハンドル
// =========================
static int introFlash1Graph = -1; // 導入画像1枚目
static int introFlash2Graph = -1; // 導入画像2枚目
static int flashSe = -1;          // 耳鳴りのSE

// ===============================
// オープニング画面の画像ハンドル
// ===============================
static int introBgGraph = -1;      // オープニング背景
static int introBlackGraph = -1;   // 画面を暗くする画像
static int introCursorGraph = -1;  // 次へ進むカーソル

// =========================
// 会話画面の画像ハンドル
// =========================
static int dialogueBgGraph = -1;     // 会話画面の背景
static int characterGraph = -1;      // キャラクター画像
static int messageWindowGraph = -1;  // セリフ表示枠
static int dialogueCursorGraph = -1; // 会話を進めるカーソル

// Sound
static int introBgm = -1;
static int introFont = -1;

// 内部のサブシーン管理用
enum TitleSubScene
{
    SUB_TITLE,
    SUB_FLASHBACK_1,
    SUB_FLASHBACK_2,
    SUB_INTRO,
    SUB_DIALOGUE
};

static TitleSubScene titleSubScene = SUB_TITLE;

static int scene = SCENE_TITLE;

// フラッシュバック演出用のタイマーとフェードのアルファ値
static int flashbackTimer = 0;
static int flashAlpha = 0;

// ストーリー導入画面の文章
static const TCHAR* introLines[] =
{
    _T("雨の夜。密室の部屋。"),
    _T("血のついたナイフを握りしめたまま佇んでいたのは一人の少女だった。"),
    _T("……被害者は、彼女の親友。そして、ショックから彼女は一切の記憶を失っている。")
};

// 表示する行
static int introLine = 0;

// 現在の行で表示する文字数
static int introCharCount = 0;

// 文字送り速度
static int introWait = 0;

// マウスの前回状態
static int introOldMouseInput = 0;

// 会話画面の文章
static const TCHAR* dialogueName = _T("あなた");

static const TCHAR* dialogueText =
_T("都合がいい。・・・実に都合がいい。\n\n")
_T("彼女の記憶が戻る前に、手持ちの証拠で追及し、")
_T("自白させなければならない。\n\n")
_T("壊さず、だが決して正気にも戻さず、")
_T("この手で終わらせる");

// 会話画面の文字送り
static int dialogueCharCount = 0;
static int dialogueWait = 0;
static int dialogueOldMouseInput = 0;

// UTF-8の1文字分のバイト数を取得
static int GetSJISCharBytes(const char* str)
{
    unsigned char c = (unsigned char)str[0];

    if (c == '\0') return 0;

    if ((c >= 0x81 && c <= 0x9F) ||
        (c >= 0xE0 && c <= 0xFC))
    {
        return 2;
    }

    return 1;
}

static int GetSJISCharCount(const char* str)
{
    int count = 0;

    while (*str != '\0')
    {
        str += GetSJISCharBytes(str);
        count++;
    }

    return count;
}

static int GetSJISByteCount(const char* str, int charCount)
{
    int bytes = 0;

    for (int i = 0; i < charCount && str[bytes] != '\0'; i++)
    {
        bytes += GetSJISCharBytes(str + bytes);
    }

    return bytes;
}

// 初期化
void InitTitleScene()
{
   // ============================
   // タイトル画面の画像読み込み
   // ============================
    bgGraph = LoadGraph(L"共有\\01タイトル\\タイトル背景.png");
    logoGraph = LoadGraph(L"共有\\01タイトル\\ロゴ透過.png");
    startGraph = LoadGraph(L"共有\\01タイトル\\始める.png");
    exitGraph = LoadGraph(L"共有\\01タイトル\\終了.png");
    cursorGraph = LoadGraph(L"共有\\01タイトル\\矢印白.png");
    titleBGM = LoadSoundMem(L"共有\\白昼夢BGM\\タイトル画面BGM.mp3");

    // =============================
    // タイトルとOPの間の導入シーン
    // =============================
    introFlash1Graph = LoadGraph(L"共有\\01-1導入前\\1コマ目.png");
    introFlash2Graph = LoadGraph(L"共有\\01-1導入前\\2コマ目.png");
    flashSe = LoadSoundMem(L"共有\\01-1導入前\\耳鳴り.mp3");

    // ==============================
    // オープニング画面の画像読み込み
    // ==============================
    introBgGraph = LoadGraph(L"共有\\02導入\\02導入背景.png");
    introBlackGraph = LoadGraph(L"共有\\02導入\\背景画像の上に被せる黒い画像.png");
    introCursorGraph = LoadGraph(L"共有\\02導入\\矢印白.png");


    // =========================
    // 会話画面の画像読み込み
    // =========================
    characterGraph = LoadGraph(L"共有\\02-1導入\\主人公.png");
    dialogueBgGraph = LoadGraph(L"共有\\02-1導入\\02-1導入背景.png");
    messageWindowGraph = LoadGraph(L"共有\\02-1導入\\メッセージウィンドウ.png");

    // Sound
    introBgm = LoadSoundMem(L"共有\\02導入\\雨音.mp3");

    if (titleBGM != -1 && CheckSoundMem(titleBGM) == 0)
    {
        PlaySoundMem(titleBGM, DX_PLAYTYPE_LOOP);
    }

    // Intro画面のフォント（サイズ36）
    introFont = CreateFontToHandle(L"Meiryo", 38, 3);

    titleSubScene = SUB_TITLE; // 初期化時にタイトルに戻す
}

// 終了時開放
void FinTitleScene()
{
    DeleteGraph(bgGraph);
    DeleteGraph(logoGraph);
    DeleteGraph(startGraph);
    DeleteGraph(exitGraph);
    DeleteGraph(cursorGraph);
    DeleteGraph(introFlash1Graph);
    DeleteGraph(introFlash2Graph);
    DeleteSoundMem(flashSe);
    DeleteGraph(introBgGraph);
    DeleteGraph(introBlackGraph);
    DeleteGraph(introCursorGraph);
    DeleteGraph(characterGraph);
    DeleteGraph(dialogueBgGraph);
    DeleteGraph(messageWindowGraph);
    DeleteSoundMem(introBgm);
    DeleteFontToHandle(introFont);
    DeleteSoundMem(titleBGM);
}


// タイトル画面の更新・描画
static void UpdateAndDrawTitle()
{
    // 背景を半透明で表示
    SetDrawBlendMode(DX_BLENDMODE_ALPHA, 214);
    DrawExtendGraph(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, bgGraph, TRUE);
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);

    // ロゴの大きさを変更
    DrawExtendGraph(
        360, 75,                 // 左上の座標
        1560, 675,               // 右下の座標
        logoGraph,
        TRUE
    );

    // マウスの座標
    int mouseX, mouseY;
    GetMousePoint(&mouseX, &mouseY);

    // 左クリックの状態
    int mouseInput = GetMouseInput();

    // STARTボタンの範囲
    int startLeft = 772;
    int startTop = 735;
    int startRight = 1148;
    int startBottom = 871;

    // EXITボタンの範囲
    int exitLeft = 772;
    int exitTop = 892;
    int exitRight = 1148;
    int exitBottom = 1009;

    // STARTにカーソルがあるか
    bool startHover =
        mouseX >= startLeft && mouseX <= startRight &&
        mouseY >= startTop && mouseY <= startBottom;

    // EXITにカーソルがあるか
    bool exitHover =
        mouseX >= exitLeft && mouseX <= exitRight &&
        mouseY >= exitTop && mouseY <= exitBottom;

    // STARTボタン画像
    DrawExtendGraph(
        startLeft, startTop,
        startRight, startBottom,
        startGraph,
        TRUE
    );

    // STARTにカーソルがあるときの三角形
    // STARTにカーソルがあるとき
    if (startHover)
    {
        DrawExtendGraph(
            startLeft - 52, startTop + 45,
            startLeft - 7, startTop + 90,
            cursorGraph,
            TRUE
        );
    }

    // EXITボタン画像
    DrawExtendGraph(
        exitLeft, exitTop,
        exitRight, exitBottom,
        exitGraph,
        TRUE
    );

    // EXITにカーソルがあるときの三角形
    if (exitHover)
    {
        DrawExtendGraph(
            exitLeft - 52, exitTop + 44,
            exitLeft - 7, exitTop + 89,
            cursorGraph,
            TRUE
        );
    }

    // 左クリックした瞬間だけ判定
    static int oldMouseInput = 0;

    bool click =
        (mouseInput & MOUSE_INPUT_LEFT) &&
        !(oldMouseInput & MOUSE_INPUT_LEFT);

    if (click)
    {
        if (startHover)
        {

            // 開始が押されたらタイトルBGMを停止する
            if (titleBGM != -1)
            {
                StopSoundMem(titleBGM);
            }
            // ゲームデータを初期化する
            ResetGameVariables();

            // STARTをクリックした場合のみ移動
            titleSubScene = SUB_FLASHBACK_1;
            flashbackTimer = 0;
            flashAlpha = 255;

            // 耳鳴りのSEを再生
            if (flashSe != -1) {
                PlaySoundMem(flashSe, DX_PLAYTYPE_BACK);
            }
        }
        else if (exitHover)
        {
            // EXITをクリックした場合のみ終了
            DxLib_End();
            exit(0);
        }
    }

    oldMouseInput = mouseInput;
}

// 導入前のフラッシュバック画面 1コマ目
static void UpdateAndDrawFlashback1()
{
    flashbackTimer++;
    if (flashbackTimer < 60) {
        // フェードイン (1秒)
        flashAlpha = (flashbackTimer * 255) / 60;
    }
    else if (flashbackTimer < 120) {
        // 表示(1秒)
        flashAlpha = 255;
    }
    else {
        // フェードアウト (1秒)
        int fadeProgress = flashbackTimer - 120;
        flashAlpha = 255 - (fadeProgress * 255) / 60;
        if (flashAlpha < 0) flashAlpha = 0;
    }

    if (introFlash1Graph != -1)
    {
        SetDrawBlendMode(DX_BLENDMODE_ALPHA, flashAlpha);
        DrawExtendGraph(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, introFlash1Graph, TRUE);
        SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
    }


    // 150フレーム(2.5秒)かけてアルファ値を0まで下げる
    if (flashbackTimer >= 150)
    {
        titleSubScene = SUB_FLASHBACK_2;
        flashbackTimer = 0;
        flashAlpha = 0;
    }
}

// 導入前のフラッシュバック画面 2コマ目
static void UpdateAndDrawFlashback2()
{
    flashbackTimer++;

    
    if (flashbackTimer < 60) {
        // フェードイン (1秒)
        flashAlpha = (flashbackTimer * 255) / 60;
    }
    else if (flashbackTimer < 120) {
        // 表示(1秒)
        flashAlpha = 255;
    }
    else {
        // フェードアウト (1秒)
        int fadeProgress = flashbackTimer - 120;
        flashAlpha = 255 - (fadeProgress * 255) / 60;
        if (flashAlpha < 0) flashAlpha = 0;
    }

    if (introFlash2Graph != -1)
    {
        SetDrawBlendMode(DX_BLENDMODE_ALPHA, flashAlpha);
        DrawExtendGraph(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, introFlash2Graph, TRUE);
        SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
    }

    // 150フレーム(2.5秒)かけてアルファ値を0まで下げる
    if (flashbackTimer >= 150)
    {
        titleSubScene = SUB_INTRO;
        introLine = 0;
        introCharCount = 0;
        introWait = 0;
        introOldMouseInput = 0;

        // オープニングの雨音BGMを再生開始
        PlaySoundMem(introBgm, DX_PLAYTYPE_LOOP);
    }
}

// 導入画面の更新・描画
static void UpdateAndDrawIntro()
{
    int white = GetColor(255, 255, 255);
    int black = GetColor(0, 0, 0);

    // Intro背景画像を画面いっぱいに表示
    DrawExtendGraph(
        0, 0,
        SCREEN_WIDTH, SCREEN_HEIGHT,
        introBgGraph,
        TRUE
    );

    // 背景の上に黒い画像を半透明で重ねる
    SetDrawBlendMode(DX_BLENDMODE_ALPHA, 255);

    DrawExtendGraph(
        0, 0,
        SCREEN_WIDTH, SCREEN_HEIGHT,
        introBlackGraph,
        TRUE
    );

    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);

    // 3行すべて表示済みなら、すべての文章を残す
    int lastLine = introLine;
    if (lastLine >= 3) lastLine = 2;

    for (int i = 0; i <= lastLine; i++)
    {
        const TCHAR* text = introLines[i];
        int length = (int)_tcslen(text);
        int showChars = (i < introLine) ? length : introCharCount;
        if (showChars > length) showChars = length;

        TCHAR displayText[2048];
        _tcsncpy_s(displayText, text, showChars);
        displayText[showChars] = _T('\0');

        DrawStringToHandle(150, 375 + i * 105, displayText, white, introFont);
    }

    // まだ表示する行がある場合、自動で文字送りする
    if (introLine < 3)
    {
        int totalChars = (int)_tcslen(introLines[introLine]);
        if (introCharCount < totalChars)
        {
            introWait++;
            if (introWait >= 3)
            {
                introCharCount++;
                introWait = 0;
            }
        }
        else
        {
            introLine++;
            introCharCount = 0;
            introWait = 0;
        }
    }

    // マウスのクリック判定
    int mouseInput = GetMouseInput();

    bool mouseClick =
        (mouseInput & MOUSE_INPUT_LEFT) &&
        !(introOldMouseInput & MOUSE_INPUT_LEFT);


    // 3行すべて表示し終えたら、右下に三角形を表示
    if (introLine >= 3)
    {
        // 右下に矢印画像を表示
        DrawExtendGraph(
                1770, 990,
                1815, 1035,
            introCursorGraph,
            TRUE
        );

        // クリックすると次のシーンへ
        if (mouseClick)
        {
            StopSoundMem(introBgm);

            titleSubScene = SUB_DIALOGUE;

            dialogueCharCount = 0;
            dialogueWait = 0;
            dialogueOldMouseInput = mouseInput;
        }
    }

    introOldMouseInput = mouseInput;
}

// 会話画面の更新・描画
static void UpdateAndDrawDialogue()
{
    SetFontSize(24);
    int white = GetColor(255, 255, 255);

    // 背景画像
    DrawExtendGraph(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, dialogueBgGraph, TRUE);

    // キャラクター画像
    DrawExtendGraph(240, 45, 1665, 975, characterGraph, TRUE);

    // メッセージウィンドウ画像
    DrawExtendGraph(345, 675, 1500, 975, messageWindowGraph, TRUE);

    // 名前
    DrawString(390, 710, dialogueName, white);  

    // セリフの文字数
    int length = (int)_tcslen(dialogueText);

    // 1文字ずつ表示
    if (dialogueCharCount < length)
    {
        dialogueWait++;

        if (dialogueWait >= 3)
        {
            dialogueCharCount++;
            dialogueWait = 0;
        }
    }

    TCHAR displayText[2048];
    _tcsncpy_s(displayText, dialogueText, dialogueCharCount);
    displayText[dialogueCharCount] = _T('\0');

    // セリフ表示
    DrawString(487, 750, displayText, white);

    // 全文表示後に進行マークを表示
    if (dialogueCharCount >= length)
    {
        DrawTriangle(
            1800, 1012,  // 右側の頂点
            1770, 990,   // 左上の頂点
            1770, 1035,  // 左下の頂点
            white,
            TRUE
        );
    }
    // デフォルトサイズに戻す
    SetFontSize(16);

    // マウスクリック判定
    int mouseInput = GetMouseInput();

    bool click =
        (mouseInput & MOUSE_INPUT_LEFT) &&
        !(dialogueOldMouseInput & MOUSE_INPUT_LEFT);

    if (click)
    {
        if (dialogueCharCount < length)
        {
            // 途中でクリックしたら全文表示
            dialogueCharCount = length;
            dialogueWait = 0;
        }
        else
        {
            // 全文表示後のクリックで証拠品画面へ
            currentScene = SCENE_EVIDENCE;
        }
    }

    dialogueOldMouseInput = mouseInput;
}

// Main.cppから毎フレーム呼ばれるメイン関数
void UpdateTitleScene()
{
    switch (titleSubScene){
    case SUB_TITLE:
        UpdateAndDrawTitle();
        break;
    case SUB_FLASHBACK_1:
        UpdateAndDrawFlashback1();
        break;
    case SUB_FLASHBACK_2:
        UpdateAndDrawFlashback2();
        break;
    case SUB_INTRO:
        UpdateAndDrawIntro();
        break;
    case SUB_DIALOGUE:
        UpdateAndDrawDialogue();
        break;
    }
}
