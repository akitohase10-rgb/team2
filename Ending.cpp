#include "DxLib.h"
#include <string>
#include "Common.h"
using namespace std;

// シーンの種類
enum EndingSubScene {
    START_BRANCH,         // ゲージの値を見てどのエンドに行くか分岐する
    SUB_END1_STEP1,       // 真犯人発覚エンド
    SUB_END1_STEP2,       // 「絶対に許さない」のシーン
    SUB_END1_STEP3,       // 事件から５年後
    SUB_END2_STEP1,       // 精神崩壊エンド
    SUB_END2_STEP2,       // 精神崩壊の５年後シーン
    SUB_END3,             // 時間切れエンド
    SUB_END4_STEP1,       // 自白エンド
    SUB_END4_STEP2,       // 自白の5年後シーン
    SUB_ENDROLL           // 共通のエンドロール
};

static EndingSubScene ed_subScene = START_BRANCH;
static int endingType = 1; // 1:0％エンド

// --- 画像ハンドル ---
static int ed_bg1 = -1;
static int ed_bg1_step2 = -1;
static int ed_bg1_step3_black = -1;
static int ed_bg1_step3_rain = -1;
static int ed_bg2 = -1;
static int ed_bg3 = -1;
static int ed_bg4_confession = -1;
static int ed_msgWindow = -1;

// --- 音声ハンドル ---
static int ed_endingBgm = -1;
static int ed_endRollBgm = -1;
static int ed_typeSe = -1;
static int ed_impactSe = -1;
static int ed_rainSe = -1;

// --- 入力管理用 ---
static int ed_oldEnterKey = 0;
static int ed_oldMouseKey = 0;

// フェードイン用の変数
static float ed_fadeAlpha = 255.0f;

// string から wstring (TCHAR) へ変換するヘルパー関数
static wstring ToWString(const string& str)
{
    if (str.empty()) return wstring();
    int size_needed = MultiByteToWideChar(CP_UTF8, 0, &str[0], (int)str.size(), NULL, 0);
    wstring wstrTo(size_needed, 0);
    MultiByteToWideChar(CP_UTF8, 0, &str[0], (int)str.size(), &wstrTo[0], size_needed);
    return wstrTo;
}


// 初期化関数
void InitEndingScene()
{
    // 画像の読み込み（必要に応じてパスを調整してください）
    ed_bg1 = LoadGraph(_T("共有\\エンディング画像\\白昼夢0％エンド.png"));
    ed_bg1_step2 = LoadGraph(_T("共有\\エンディング画像\\0％追加エンド.png"));
    ed_bg1_step3_black = LoadGraph(_T("共有\\エンディング画像\\ed1_step3_black.png"));
    ed_bg1_step3_rain = LoadGraph(_T("共有\\エンディング画像\\過去は消えない.png"));
    ed_bg2 = LoadGraph(_T("共有\\エンディング画像\\白昼夢100％エンド.png"));
    ed_bg3 = LoadGraph(_T("共有\\エンディング画像\\白昼夢時間切れエンド.png"));
    ed_bg4_confession = LoadGraph(_T("共有\\エンディング画像\\白昼夢クリアエンド.png"));
    ed_msgWindow = LoadGraph(_T("共有\\エンディング画像\\メッセージウィンドウ.png"));

    // 音声の読み込み
    ed_endingBgm = LoadSoundMem(_T("共有\\白昼夢BGM\\怪しいBGM3.mp3"));
    ed_endRollBgm = LoadSoundMem(_T("共有\\白昼夢BGM\\悲しげなBGM.mp3"));
    ed_typeSe = LoadSoundMem(_T("キーボードの早打ち1.mp3"));
    ed_impactSe = LoadSoundMem(_T("机をドンと叩く.mp3"));
    ed_rainSe = LoadSoundMem(_T("雨が降る1.mp3"));

    // 最初にどのエンディングから始めるかをゲージの値で自動判定する
    ed_subScene = START_BRANCH;
    ed_oldEnterKey = CheckHitKey(KEY_INPUT_RETURN);
    ed_oldMouseKey = GetMouseInput();
    ed_fadeAlpha = 255.0f; // エンディングは暗転状態からスタート
}

// 終了時開放
void FinEndingScene()
{
    DeleteGraph(ed_bg1);
    DeleteGraph(ed_bg1_step2);
    DeleteGraph(ed_bg1_step3_black);
    DeleteGraph(ed_bg1_step3_rain);
    DeleteGraph(ed_bg2);
    DeleteGraph(ed_bg3);
    DeleteGraph(ed_bg4_confession);
    DeleteGraph(ed_msgWindow);

    DeleteSoundMem(ed_endingBgm);
    DeleteSoundMem(ed_endRollBgm);
    DeleteSoundMem(ed_typeSe);
    DeleteSoundMem(ed_impactSe);
    DeleteSoundMem(ed_rainSe);
}

// Main.cppから毎フレーム呼ばれるメイン関数
void UpdateEndingScene()
{
    // 入力状態の取得
    int currentEnter = CheckHitKey(KEY_INPUT_RETURN);
    int currentMouse = GetMouseInput();

    bool enterPressed = (currentEnter == 1 && ed_oldEnterKey == 0);
    bool mousePressed = ((currentMouse & MOUSE_INPUT_LEFT) != 0 && (ed_oldMouseKey & MOUSE_INPUT_LEFT) == 0);
    bool decidePressed = enterPressed || mousePressed;

    // エンディング分岐処理
    if (ed_subScene == START_BRANCH)
    {
        // 0％エンド
        if (Nowgauge <= 0)
        {
            endingType = 1;
            ed_subScene = SUB_END1_STEP1;
        }
        // 100％エンド
        else if (Nowgauge >= 100)
        {
            endingType = 2;
            ed_subScene = SUB_END2_STEP1;
        }
        else if (questionCount == 10)
        {
            // 時間切れ・追及不可エンド
            if (Nowgauge >= 1 && Nowgauge <= 59)
            {
                endingType = 3;
                ed_subScene = SUB_END3;
            }
            // 自白成功エンド
            else if (Nowgauge >= 60 && Nowgauge <= 99)
            {
                endingType = 4;
                ed_subScene = SUB_END4_STEP1;
            }
        }
    }
    
    // BGMの再生
    if (ed_subScene != SUB_ENDROLL)
    {
        if (CheckSoundMem(ed_endingBgm) == 0)
        {
            PlaySoundMem(ed_endingBgm, DX_PLAYTYPE_LOOP);
        }
    }
    else
    {
        StopSoundMem(ed_endingBgm);
        if (CheckSoundMem(ed_endRollBgm) == 0)
        {
            PlaySoundMem(ed_endRollBgm, DX_PLAYTYPE_LOOP);
        }
    }

    // 各エンディングのサブシーン処理
    if (ed_subScene == SUB_END1_STEP1)
    {
        // 0％エンド（真犯人発覚）
        DrawExtendGraph(0, 0, 1920, 1080, ed_bg1, TRUE);
        SetFontSize(28);
        DrawString(760, 950, _T("[Enter] またはクリックで進む"), GetColor(200, 200, 200));

        if (decidePressed) {
            ed_subScene = SUB_END1_STEP2;
        }
    }
    else if (ed_subScene == SUB_END1_STEP2)
    {
        // 0％エンド・ステップ2
        DrawExtendGraph(0, 0, 1920, 1080, ed_bg1_step2, TRUE);
        struct MessagePage {
            const TCHAR* line1;
            const TCHAR* line2;
        };

        static MessagePage messages[] = {
            { _T("絶対に許さない"), _T("あの子の未来を奪って、私の記憶まで弄んで……") },            // 1つ目
            { _T("あなたがこれからどんな罰を受けようと"), _T("あの夜の罪も、あの子の命も、") },      // 2つ目
            { _T("二度と償えはしない……"), _T("") }                                                 // 3つ目（最後）
        };
        int totalMessages = 3;

        static int currentMsgIndex = 0;
        static int textTimer = 0;
        static int visibleCharCount = 0;

        MessagePage currentPage = messages[currentMsgIndex];
        int len1 = (int)_tcslen(currentPage.line1);
        int len2 = (int)_tcslen(currentPage.line2);
        int totalLen = len1 + len2;

        // 3つ目のページ
        int textInterval = 4;
        if (currentMsgIndex == totalMessages - 1) {
            textInterval = 12;
        }

        // 文字送り＆タイプ音
        if (visibleCharCount < totalLen) {
            if (CheckSoundMem(ed_typeSe) == 0) {
                PlaySoundMem(ed_typeSe, DX_PLAYTYPE_BACK);
            }

            textTimer++;
            if (textTimer >= textInterval) {
                textTimer = 0;
                visibleCharCount += 2;
                if (visibleCharCount > totalLen) {
                    visibleCharCount = totalLen;
                }
            }
        }
        else {
            if (CheckSoundMem(ed_typeSe) == 1) {
                StopSoundMem(ed_typeSe);
            }
        }

        // メッセージウィンドウの描画
        DrawExtendGraph(150, 720, 1770, 1020, ed_msgWindow, TRUE);

        TCHAR disp1[256] = { 0 };
        TCHAR disp2[256] = { 0 };

        if (visibleCharCount <= len1) {
            _tcsncpy_s(disp1, currentPage.line1, visibleCharCount);
        }
        else {
            _tcscpy_s(disp1, currentPage.line1);
            int count2 = visibleCharCount - len1;
            if (count2 > len2) count2 = len2;
            _tcsncpy_s(disp2, currentPage.line2, count2);
        }

        // テキストの描画
        if (currentMsgIndex == 2) {
            SetFontSize(54);
            DrawString(680, 830, disp1, GetColor(255, 255, 255));
        }
        else {
            SetFontSize(50);
            DrawString(400, 795, disp1, GetColor(255, 255, 255));
            DrawString(400, 870, disp2, GetColor(255, 255, 255));
        }

        // クリックまたはエンターでのページ送り・全表示スキップ判定
        if (decidePressed) {
            if (visibleCharCount < totalLen) {
                // 途中なら一瞬で全文を表示する
                visibleCharCount = totalLen;
                StopSoundMem(ed_typeSe);
            }
            else {
                // 全文表示済みなら次のページへ
                currentMsgIndex++;
                visibleCharCount = 0;
                textTimer = 0;
                StopSoundMem(ed_typeSe);

                // すべてのページが終わったら次のステップ（5年後・雨）へ移行
                if (currentMsgIndex >= totalMessages) {
                    currentMsgIndex = 0; // 次回のためにリセット
                    visibleCharCount = 0;
                    ed_subScene = SUB_END1_STEP3;
                }
            }
        }
    }
    else if (ed_subScene == SUB_END1_STEP3)
    {
        // サブステップの管理用（0: 黒背景テキスト表示, 1: 雨のシーン＋「過去は消えない」）
        static int subStep = 0;

        // 文字送り用変数
        static const TCHAR* text1 = _T("事件から５年後");
        static const TCHAR* text2 = _T("私は釈放される刑事のもとを訪れた");
        static int textTimer1 = 0;
        static int charCount1 = 0;
        static int charCount2 = 0;
        static int typingPhase = 0; // 0: 1行目, 1: 2行目

        // 雨のシーン用文字送り
        static const TCHAR* rainText = _T("過去は消えない");
        static int rainCharCount = 0;
        static int rainTextTimer = 0;

        int lenText1 = (int)_tcslen(text1);
        int lenText2 = (int)_tcslen(text2);
        int lenRain = (int)_tcslen(rainText);

        if (subStep == 0)
        {
            // 真っ黒な背景を描画
            DrawExtendGraph(0, 0, 1920, 1080, ed_bg1_step3_black, TRUE);

            // 1文字ずつのタイプライター風表示
            int textInterval = 6; // 少しゆっくりめの速度
            textTimer1++;
            if (textTimer1 >= textInterval) {
                textTimer1 = 0;
                if (typingPhase == 0) {
                    charCount1 += 2;
                    if (charCount1 >= lenText1) {
                        charCount1 = lenText1;
                        typingPhase = 1;
                    }
                }
                else if (typingPhase == 1) {
                    charCount2 += 2;
                    if (charCount2 >= lenText2) {
                        charCount2 = lenText2;
                    }
                }
            }

            // テキストの描画
            SetFontSize(56);
            TCHAR disp1[256] = { 0 };
            TCHAR disp2[256] = { 0 };
            _tcsncpy_s(disp1, text1, charCount1);
            _tcsncpy_s(disp2, text2, charCount2);

            DrawString(800, 420, disp1, GetColor(255, 255, 255));
            SetFontSize(60);
            DrawString(550, 530, disp2, GetColor(255, 255, 255));

            // すべて表示し終えた後、またはクリック/エンターで次の雨のシーンへ移行
            bool isFinished = (charCount1 >= lenText1 && charCount2 >= lenText2);
            if (decidePressed) {
                if (!isFinished) {
                    // 途中なら一文字ずつを全表示にスキップ
                    charCount1 = lenText1;
                    charCount2 = lenText2;
                    typingPhase = 1;
                }
                else {
                    // 全表示が終わっていれば次の雨のシーンへ
                    subStep = 1;
                }
            }
        }
        else if (subStep == 1)
        {
            // 雨の中のイラスト（ed_bg1_step3_rain）に切り替え
            DrawExtendGraph(0, 0, 1920, 1080, ed_bg1_step3_rain, TRUE);
            DrawExtendGraph(150, 720, 1770, 1020, ed_msgWindow, TRUE);

            // 「過去は消えない」の文字送り
            if (rainCharCount < lenRain) {
                if (CheckSoundMem(ed_typeSe) == 0) {
                    PlaySoundMem(ed_typeSe, DX_PLAYTYPE_BACK);
                }
                int textInterval = 15;
                rainTextTimer++;
                if (rainTextTimer >= textInterval) {
                    rainTextTimer = 0;
                    rainCharCount += 2;
                    if (rainCharCount > lenRain) {
                        rainCharCount = lenRain;
                    }
                }
            }
            else {
                if (CheckSoundMem(ed_typeSe) == 1) {
                    StopSoundMem(ed_typeSe);
                }
            }

            SetFontSize(68);
            TCHAR dispRain[256] = { 0 };
            _tcsncpy_s(dispRain, rainText, rainCharCount);
            DrawString(750, 830, dispRain, GetColor(255, 255, 255));

            // クリックでエンドロールへ進む
            if (decidePressed) {
                if (rainCharCount < lenRain) {
                    rainCharCount = lenRain;
                    StopSoundMem(ed_typeSe);
                }
                else {
                    StopSoundMem(ed_typeSe);
                    StopSoundMem(ed_endingBgm);
                    subStep = 0;
                    charCount1 = 0;
                    charCount2 = 0;
                    typingPhase = 0;
                    rainCharCount = 0;
                    ed_subScene = SUB_ENDROLL;
                }
            }
        }
    }
    else if (ed_subScene == SUB_END2_STEP1)
    {
        // 100％エンド（精神崩壊）
        DrawExtendGraph(0, 0, 1920, 1080, ed_bg2, TRUE);
        SetFontSize(28);
        DrawString(760, 950, _T("[Enter] またはクリックで進む"), GetColor(200, 200, 200));

        if (decidePressed) {
            ed_subScene = SUB_END2_STEP2;
        }
    }
    else if (ed_subScene == SUB_END2_STEP2)
    {
        // 精神崩壊５年後シーン
        DrawExtendGraph(0, 0, 1920, 1080, ed_bg1_step3_black, TRUE);
        static int subState = 0;
        // メッセージデータ構造体（メッセージウィンドウ用）
        struct MessagePage {
            const TCHAR* line1;
            const TCHAR* line2;
        };

        static MessagePage messages[] = {
            // 1ページ目
            { _T("彼女は今も、あの白い病院のベッドの上で……"), _T("二度と戻らない言葉を紡ぎ続けている。") },
            // 2ページ目
            { _T("壊れた人形は、もう二度と真実を語らない。"), _T("誰も私を疑わず、誰もあの夜の答えにたどり着けない。") },
            // 3ページ目（最後）
            { _T("これでいい。……これこそが、私にとって最も安全で、"),_T("完璧な結末だ。") }
        };
        int totalMessages = 3;

        static int currentMsgIndex = 0;
        static int textTimer = 0;
        static int visibleCharCount = 0;

        if (subState == 0)
        {
            SetFontSize(62);
            DrawString(700, 500, _T("あれから５年が過ぎた"), GetColor(255, 255, 255));

            if (decidePressed)
            {
                subState = 1; // メッセージウィンドウのテキスト送りへ
                currentMsgIndex = 0;
                visibleCharCount = 0;
                textTimer = 0;
            }
        }
        else if (subState == 1)
        {
            MessagePage currentPage = messages[currentMsgIndex];
            int len1 = (int)_tcslen(currentPage.line1);
            int len2 = (int)_tcslen(currentPage.line2);
            int totalLen = len1 + len2;

            int textInterval = 4; // 文字送りの速度

            // 文字送り＆タイプ音再生
            if (visibleCharCount < totalLen)
            {
                if (CheckSoundMem(ed_typeSe) == 0) {
                    PlaySoundMem(ed_typeSe, DX_PLAYTYPE_BACK);
                }

                textTimer++;
                if (textTimer >= textInterval) {
                    textTimer = 0;
                    visibleCharCount += 2;
                    if (visibleCharCount > totalLen) {
                        visibleCharCount = totalLen;
                    }
                }
            }
            else
            {
                if (CheckSoundMem(ed_typeSe) == 1) {
                    StopSoundMem(ed_typeSe);
                }
            }

            // メッセージウィンドウの描画
            DrawExtendGraph(150, 720, 1770, 1020, ed_msgWindow, TRUE);

            TCHAR disp1[256] = { 0 };
            TCHAR disp2[256] = { 0 };

            if (visibleCharCount <= len1) {
                _tcsncpy_s(disp1, currentPage.line1, visibleCharCount);
            }
            else {
                _tcscpy_s(disp1, currentPage.line1);
                int count2 = visibleCharCount - len1;
                if (count2 > len2) count2 = len2;
                _tcsncpy_s(disp2, currentPage.line2, count2);
            }

            // テキストの描画
            SetFontSize(46);
            if (currentPage.line2[0] == _T('\0')) {
                // 3ページ目（1行だけ）の表示位置調整
                DrawString(300, 830, disp1, GetColor(255, 255, 255));
            }
            else {
                // 1・2ページ目（2行セット）の表示位置
                DrawString(300, 795, disp1, GetColor(255, 255, 255));
                DrawString(300, 870, disp2, GetColor(255, 255, 255));
            }

            // 入力判定
            if (decidePressed)
            {
                if (visibleCharCount < totalLen) {
                    // まだ送られている最中なら全文一括表示
                    visibleCharCount = totalLen;
                    StopSoundMem(ed_typeSe);
                }
                else {
                    // 表示完了していたら次のページへ
                    currentMsgIndex++;
                    visibleCharCount = 0;
                    textTimer = 0;
                    StopSoundMem(ed_typeSe);

                    // 全ページ終わったら共通エンドロールへ
                    if (currentMsgIndex >= totalMessages) {
                        StopSoundMem(ed_endingBgm);
                        subState = 0; // 次回用に初期化
                        currentMsgIndex = 0;
                        visibleCharCount = 0;
                        ed_subScene = SUB_ENDROLL;
                    }
                }
            }
        }
    }
    else if (ed_subScene == SUB_END3)
    {
        // 時間切れエンド（沈黙）
        DrawExtendGraph(0, 0, 1920, 1080, ed_bg3, TRUE);
        SetFontSize(28);
        DrawString(760, 950, _T("[Enter] またはクリックで進む"), GetColor(200, 200, 200));

        if (decidePressed) {
            StopSoundMem(ed_endingBgm);
            ed_subScene = SUB_ENDROLL;
        }
    }
    else if (ed_subScene == SUB_END4_STEP1)
    {
        // 自白エンド（ゲームクリア）
        DrawExtendGraph(0, 0, 1920, 1080, ed_bg4_confession, TRUE);
        SetFontSize(28);
        DrawString(760, 950, _T("[Enter] またはクリックで進む"), GetColor(200, 200, 200));

        if (decidePressed) {
            ed_subScene = SUB_END4_STEP2;
        }
    }
    else if (ed_subScene == SUB_END4_STEP2)
    {
        // 自白から5年後
        DrawExtendGraph(0, 0, 1920, 1080, ed_bg1_step3_black, TRUE);
        static int subState = 0;

        // メッセージデータ構造体（メッセージウィンドウ用）
        struct MessagePage {
            const TCHAR* line1;
            const TCHAR* line2;
        };

        static MessagePage messages[] = {
            // 1ページ目
            { _T("彼女は今も、私が仕組んだ物語を信じ込み、"), _T("私を救いだと涙を流す。") },
            // 2ページ目
            { _T("滑稽だ。だが、それでいい。"), _T("") },
            // 3ページ目（最後）
            { _T("真実などどうでもいい。私の不安は、"), _T("彼女の壊れた脳裏に完璧に塗り替えられたのだから。") }
        };
        int totalMessages = 3;

        static int currentMsgIndex = 0;
        static int textTimer = 0;
        static int visibleCharCount = 0;

        if (subState == 0)
        {
            SetFontSize(62);
            DrawString(700, 500, _T("あれから５年が過ぎた"), GetColor(255, 255, 255));

            if (decidePressed)
            {
                subState = 1; // メッセージウィンドウのテキスト送りへ
                currentMsgIndex = 0;
                visibleCharCount = 0;
                textTimer = 0;
            }
        }
        else if (subState == 1)
        {
            MessagePage currentPage = messages[currentMsgIndex];
            int len1 = (int)_tcslen(currentPage.line1);
            int len2 = (int)_tcslen(currentPage.line2);
            int totalLen = len1 + len2;

            int textInterval = 4; // 文字送りの速度

            // 文字送り＆タイプ音再生
            if (visibleCharCount < totalLen)
            {
                if (CheckSoundMem(ed_typeSe) == 0) {
                    PlaySoundMem(ed_typeSe, DX_PLAYTYPE_BACK);
                }

                textTimer++;
                if (textTimer >= textInterval) {
                    textTimer = 0;
                    visibleCharCount += 2;
                    if (visibleCharCount > totalLen) {
                        visibleCharCount = totalLen;
                    }
                }
            }
            else
            {
                if (CheckSoundMem(ed_typeSe) == 1) {
                    StopSoundMem(ed_typeSe);
                }
            }
            // メッセージウィンドウの描画
            DrawExtendGraph(150, 720, 1770, 1020, ed_msgWindow, TRUE);

            TCHAR disp1[256] = { 0 };
            TCHAR disp2[256] = { 0 };

            if (visibleCharCount <= len1) {
                _tcsncpy_s(disp1, currentPage.line1, visibleCharCount);
            }
            else {
                _tcscpy_s(disp1, currentPage.line1);
                int count2 = visibleCharCount - len1;
                if (count2 > len2) count2 = len2;
                _tcsncpy_s(disp2, currentPage.line2, count2);
            }
            // テキストの描画
            SetFontSize(46);
            if (currentPage.line2[0] == _T('\0')) {
                DrawString(300, 830, disp1, GetColor(255, 255, 255));
            }
            else {
                DrawString(300, 795, disp1, GetColor(255, 255, 255));
                DrawString(300, 870, disp2, GetColor(255, 255, 255));
            }

            // 入力判定
            if (decidePressed)
            {
                if (visibleCharCount < totalLen) {
                    // まだ送られている最中なら全文一括表示
                    visibleCharCount = totalLen;
                    StopSoundMem(ed_typeSe);
                }
                else {
                    // 表示完了していたら次のページへ
                    currentMsgIndex++;
                    visibleCharCount = 0;
                    textTimer = 0;
                    StopSoundMem(ed_typeSe);

                    // 全ページ終わったら共通エンドロールへ
                    if (currentMsgIndex >= totalMessages) {
                        StopSoundMem(ed_endingBgm);
                        subState = 0; // 次回用に初期化
                        currentMsgIndex = 0;
                        visibleCharCount = 0;
                        ed_subScene = SUB_ENDROLL;
                    }
                }
            }
        }
    }
    else if (ed_subScene == SUB_ENDROLL)
    {
        // 共通エンドロール
        SetFontSize(40);
        DrawString(700, 500, _T("――すべては、白昼夢のなかに。"), GetColor(255, 255, 255));
        SetFontSize(28);
        DrawString(760, 950, _T("[Enter] またはクリックで進む"), GetColor(200, 200, 200));

        if (decidePressed) {
            StopSoundMem(ed_endRollBgm);
            // タイトル画面へ戻る！
            currentScene = SCENE_TITLE;
        }
    }

    // 入力状態の保存
    ed_oldEnterKey = currentEnter;
    ed_oldMouseKey = currentMouse;

    // フェードインの処理
    if (ed_fadeAlpha > 0.0f)
    {
        ed_fadeAlpha -= 5.0f;  // 明るくなるスピード
        if (ed_fadeAlpha < 0.0f)
        {
            ed_fadeAlpha = 0.0f;
        }

        SetDrawBlendMode(DX_BLENDMODE_ALPHA, (int)ed_fadeAlpha);
        DrawBox(0, 0, 1920, 1080, GetColor(0, 0, 0), TRUE);
        SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
    }

}