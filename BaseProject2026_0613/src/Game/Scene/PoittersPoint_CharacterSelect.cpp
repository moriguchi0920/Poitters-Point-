//---------------------------------------------------------------------------
//! @file   PoittersPoint_CharacterSelect.cpp
//! @brief  PoittersPoint のキャラクターセレクトシーン
//! @details 操作
//!          ・←→ : 枠(1P〜4P)を選ぶ。「戻る」ボタンも含めて一周する(戻る → 1P → CPU1 → CPU2 → CPU3 → 戻る)
//!            (「戻る」を選んでいる時は → / ↑ / BackSpace で 1P の枠、← で CPU3 の枠へ。スペースでタイトルに戻るかの確認)
//!          ・↑↓ : 選んでいる枠のキャラクターを切り替える(忍者の次が「ランダム」。START した時に本当のキャラクターが決まる)
//!          ・スペース / Enter : 選んでいる枠のキャラクターを決定 → READY!(READY の枠は ↑↓ で変えられない)
//!            決めてもカーソルは他の枠へ移らない(4人で遊ぶ時は、それぞれが自分の枠を決めるため)
//!          ・BackSpace : 選んでいる枠の READY を取り消す。READY でなければタイトルに戻るかの確認を開く
//!          ・全員 READY になると下の START ボタンへ。←→ で「戻る」と「START」を選び、スペースで決定
//!            (↑ / BackSpace で最後に決めた枠の READY を取り消して、キャラクター選択に戻る)
//!          デバッグ操作(パッドをつなげない今、4人で遊ぶ時の動きを確かめるため)
//!          ・1〜4 : その番号の枠を操作する(その枠のプレイヤーのパッドで押したつもり)
//!          ・F7   : 選んでいる枠を 人間 ⇔ CPU に切り替える(1P の枠は必ず人間なので切り替えない)
//---------------------------------------------------------------------------
// 自分が一番上
#include "PoittersPoint_CharacterSelect.h"
// 自作系
#include "PoittersPoint_Stage.h"
#include "PoittersPoint_Title.h"
// システム
#include <System/Scene.h>
#include <System/Component/ComponentModel.h>

#include <Game/Object/PoittersPoint_Camera.h>
#include <Game/System/PoittersPoint_CharacterData.h>
#include <Game/System/PoittersPoint_HUD.h>

#include <algorithm>
#include <cmath>
#include <cstring>

namespace PoittersPoint {

namespace {
//===========================================================================
// レイアウト
//===========================================================================
// レイアウトの基準解像度(この大きさで座標を決め、実際の画面サイズに合わせて拡大縮小する)
constexpr float BASE_W = 1280.0f;
constexpr float BASE_H = 720.0f;

constexpr int CHAR_COUNT   = static_cast<int>(CharacterType::Count);    //!< キャラクターの種類の数
constexpr int RANDOM_INDEX = CHAR_COUNT;        //!< 「ランダム」の番号(キャラクターの後ろに並ぶ。START の時に本当のキャラクターに決まる)
constexpr int SELECT_COUNT = CHAR_COUNT + 1;    //!< ↑↓ で選べる数(キャラクター + ランダム)
constexpr int SLOT_COUNT   = PoittersPoint_CharacterSelect::SLOT_COUNT;

// 枠
constexpr float CARD_WIDTH   = 270.0f;
constexpr float CARD_HEIGHT  = 480.0f;
constexpr float CARD_SPACING = 20.0f;
constexpr float GUIDE_CY     = 38.0f;    //!< 上の操作案内の帯の縦の真ん中
constexpr float CARD_TOP     = 94.0f;    //!< 上の操作案内の帯(高さ 48)と、選んでいる枠の上の ▼ カーソルが重ならない高さ
constexpr float CARDS_WIDTH  = CARD_WIDTH * SLOT_COUNT + CARD_SPACING * (SLOT_COUNT - 1);
constexpr float CARDS_LEFT   = (BASE_W - CARDS_WIDTH) * 0.5f;
constexpr float CARDS_BOTTOM = CARD_TOP + CARD_HEIGHT;

// 枠の中の区切り(枠の上端からの距離)
constexpr float HEADER_BOTTOM = 30.0f;     //!< 一番上の 1P / CPU1 の帯
constexpr float PLATE_BOTTOM  = 88.0f;     //!< キャラクター名の帯
constexpr float INFO_TOP      = 292.0f;    //!< 下の性能表示の始まり(ここまでがモデルを立たせる所)

// モデル
constexpr float MODEL_FEET_Y = INFO_TOP - 32.0f;    //!< モデルの足元の高さ(枠の上端から。下の ▼ の少し上)
constexpr float MODEL_SCALE  = 0.026f;              //!< セレクト画面での表示の大きさ(枠のモデルの所に全身が収まる大きさ)
constexpr float MODEL_YAW    = -20.0f;              //!< 少し斜めを向かせる角度

// 決定ボタン(枠の下の余白の真ん中に置く)
constexpr float BUTTON_W = 250.0f;
constexpr float BUTTON_H = 64.0f;
constexpr float BUTTON_X = (BASE_W - BUTTON_W) * 0.5f;
constexpr float BUTTON_Y = CARDS_BOTTOM + (BASE_H - CARDS_BOTTOM - BUTTON_H) * 0.5f;

// 戻るボタン(決定ボタンと同じ高さで、1P の枠の下に寄せる。決定より少し小さく控えめに)
constexpr float BACK_W = 150.0f;
constexpr float BACK_H = 50.0f;
constexpr float BACK_X = CARDS_LEFT;
constexpr float BACK_Y = BUTTON_Y + (BUTTON_H - BACK_H) * 0.5f;

constexpr float CHANGE_TIME      = 0.28f;    //!< キャラクター切り替え演出の長さ(秒)
constexpr float READY_STAMP_TIME = 0.32f;    //!< READY! のスタンプが押されるまでの長さ(秒)
constexpr float READY_JUMP_TIME  = 0.45f;    //!< READY にした時にモデルが跳ぶ長さ(秒)

//! 最後に START した時の枠ごとの決定内容(キャラクターセレクトを通らずに Stage を開いた時は、1P が人間で全員が騎士)
std::array<PoittersPoint_CharacterSelect::SlotEntry, SLOT_COUNT> g_last_entries = {
    {
     {CharacterType::Knight, true},
     {CharacterType::Knight, false},
     {CharacterType::Knight, false},
     {CharacterType::Knight, false},
     }
};

//! 基準解像度の座標を実際の画面の座標に変える(縦横比が違う時は中央に寄せる)
struct Layout
{
    float scale_;
    float offset_x_;
    float offset_y_;

    Layout()
    {
        scale_    = std::min(WINDOW_W / BASE_W, WINDOW_H / BASE_H);
        offset_x_ = (WINDOW_W - BASE_W * scale_) * 0.5f;
        offset_y_ = (WINDOW_H - BASE_H * scale_) * 0.5f;
    }
    float X(float v) const { return offset_x_ + v * scale_; }
    float Y(float v) const { return offset_y_ + v * scale_; }
    float S(float v) const { return v * scale_; }
};

//! 画面上での枠の位置
struct CardRect
{
    float left_, top_, right_, bottom_, w_, h_;
    float cx() const { return (left_ + right_) * 0.5f; }
};

CardRect GetCardRect(const Layout& l, int i)
{
    CardRect r;
    r.left_   = l.X(CARDS_LEFT + i * (CARD_WIDTH + CARD_SPACING));
    r.top_    = l.Y(CARD_TOP);
    r.w_      = l.S(CARD_WIDTH);
    r.h_      = l.S(CARD_HEIGHT);
    r.right_  = r.left_ + r.w_;
    r.bottom_ = r.top_ + r.h_;
    return r;
}

//! 0→1 を最初は速く、最後はゆっくりにする
float EaseOut(float t)
{
    t = std::clamp(t, 0.0f, 1.0f);
    return 1.0f - (1.0f - t) * (1.0f - t) * (1.0f - t);
}

//===========================================================================
// キャラクターごとのデザインと、性能の目安
//===========================================================================
//! 枠の飾りの種類
enum class Motif
{
    Magic,     //!< 魔法陣と瞬く星。2.4 秒ごとに魔法陣が発動する(魔法使い)
    Power,     //!< 1.8 秒ごとに突き出す拳・集中線・足元の闘気(武闘家)
    Knight,    //!< 盾の紋章・回る後光・光の筋・金の粒(騎士)
    Ninja,     //!< 月と斬撃の線と竹林。2.2 秒ごとに大きな一太刀(忍者)
    Random,    //!< 大きな「？」(色がキャラクターの色を順に回る)と、昇っていく小さな「？」(ランダム)
};

//! 性能ゲージの項目
enum Stat
{
    STAT_HP,       //!< 体力
    STAT_MOVE,     //!< 移動速度
    STAT_LIFT,     //!< 持ち上げ速度
    STAT_SLIDE,    //!< 回避距離(回避行動(スライド)1回で進む距離)
    STAT_COUNT,
};

//! キャラクター1体分の見た目の設定
//! @note 性能ゲージは ToDo.md「キャラクター（想定）」の表を 5 段階にしたもの(3 = 基準・普通)。
//!       ・はっきり差がある(低い / 遅い / 短い・多い / 早い / 長い) = ±2、「やや」= ±1
//!       ・体力は「忍者 < 魔法使い < 基準(騎士) < 武闘家」の順を守る
//!       データ(CharacterData)の数値はまだ全員同じなので、A9 で性能差を入れたらデータから出すように変える
struct CardTheme
{
    Motif        motif_;
    const char*  tag_;                  //!< 名前の下の英字のタイプ表示
    unsigned int top_;                  //!< 背景グラデーションの上の色
    unsigned int bottom_;               //!< 背景グラデーションの下の色
    unsigned int accent_;               //!< メインの色(枠・名前の帯)
    unsigned int light_;                //!< 差し色
    int          stats_[STAT_COUNT];    //!< 体力・移動・持ち上げ・回避距離 (1〜5)
    const char*  passive_;              //!< パッシブ(仕様)
    const char*  special_name_;         //!< 必殺技の名前(仮の名前。チームで決めたら差し替える)
    const char*  special_desc_;         //!< 必殺技の説明(仕様の効果を、遊ぶ人向けの言葉にしたもの。'\n' で改行)
};

// 並びは CharacterType と同じ(魔法使い・武闘家(パワー系)・騎士・忍者)。最後がランダム
const CardTheme& GetTheme(int index)
{
    static const CardTheme themes[SELECT_COUNT] = {
        // 魔法使い: 持ち上げ 遅い / 体力 基準より低い / 移動 普通 / スライド 長い
        { Motif::Magic,
         "MAGIC",  GetColor(78, 36, 140),
         GetColor(18,  8, 48),
         GetColor(170, 100, 255),
         GetColor(120, 235, 255),
         {2, 3, 1, 5},
         u8"必殺ゲージが早く溜まる", u8"テンペスト",// 仕様: 前方に広めの竜巻
u8"巨大な竜巻を呼び、\n前方をまとめて吹き飛ばす"                                                  },
        // 武闘家(パワー系): 持ち上げ 早い / 体力 基準より多い / 移動 遅い / スライド 短い
        { Motif::Power,
         "POWER", GetColor(170, 50,  20),
         GetColor(48, 12,  6),
         GetColor(255, 120,  30),
         GetColor(255, 215,  60),
         {5, 1, 5, 1},
         u8"あまり吹っ飛ばない",       u8"震脚", // 仕様: 一定時間、周りの移動速度が下がる
 u8"大地を踏み鳴らし、\n周りの足をしばらく鈍らせる"  },
        // 騎士(基準): 持ち上げ 普通 / 体力 基準 / 移動 やや遅い / スライド 普通
        {Motif::Knight,
         "GUARD",  GetColor(36, 72, 150),
         GetColor(10, 20, 54),
         GetColor(235, 195,  80),
         GetColor(210, 228, 255),
         {3, 2, 3, 3},
         u8"受けるダメージを軽減",     u8"旋風斬", // 仕様: 周囲に円形の斬撃
 u8"剣を大きくひと回しし、\n周りの敵をまとめて斬る"},
        // 忍者: 持ち上げ 普通 / 体力 魔法使いより低い / 移動 早い / スライド 長い
        { Motif::Ninja,
         "SPEED",  GetColor(32, 56,  48),
         GetColor(6, 10, 12),
         GetColor(80, 225, 140),
         GetColor(235,  60,  70),
         {1, 5, 3, 5},
         u8"一定確率で死亡回避",   u8"毒霧の術",       // 仕様: 範囲毒ダメージ(エリア)
       u8"猛毒の霧を残し、\n踏み込んだ敵をむしばむ"  },
        // ランダム: 試合が始まるまで何になるか分からないので、性能も特性も「？」のまま(性能ゲージは使わない)
        {Motif::Random,
         "RANDOM",  GetColor(58, 58,  78),
         GetColor(14, 14, 22),
         GetColor(205, 205, 225),
         GetColor(255, 230, 120),
         {0, 0, 0, 0},
         u8"？？？",     u8"？？？",
         u8"だれになるかは\n試合が始まってのお楽しみ"                                                },
    };
    return themes[std::clamp(index, 0, SELECT_COUNT - 1)];
}

const char* GetCharacterName(int index)
{
    if(index == RANDOM_INDEX)
        return u8"ランダム";
    return GetCharacterData(static_cast<CharacterType>(std::clamp(index, 0, CHAR_COUNT - 1))).name_;
}

//===========================================================================
// 描画の小物
//===========================================================================
unsigned int LerpColor(unsigned int a, unsigned int b, float t)
{
    int ar, ag, ab, br, bg, bb;
    GetColor2(a, &ar, &ag, &ab);
    GetColor2(b, &br, &bg, &bb);
    auto mix = [t](int x, int y) { return static_cast<int>(x + (y - x) * t); };
    return GetColor(mix(ar, br), mix(ag, bg), mix(ab, bb));
}

//! ランダムの枠の「？」の色(キャラクターの色を順に回る。ルーレットのような見た目にする)
unsigned int GetRandomCycleColor(float time)
{
    const float p    = time * 1.5f;
    const int   from = static_cast<int>(p) % CHAR_COUNT;
    const int   to   = (from + 1) % CHAR_COUNT;
    return LerpColor(GetTheme(from).accent_, GetTheme(to).accent_, p - floorf(p));
}

void SetAlpha(float alpha)
{
    SetDrawBlendMode(DX_BLENDMODE_ALPHA, std::clamp(static_cast<int>(alpha * 255.0f), 0, 255));
}

void SetAdd(float alpha)
{
    SetDrawBlendMode(DX_BLENDMODE_ADD, std::clamp(static_cast<int>(alpha * 255.0f), 0, 255));
}

void ResetBlend()
{
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
}

//! 描く範囲を四角に限る(ClearClip で元に戻す)
void SetClip(float x1, float y1, float x2, float y2)
{
    SetDrawArea(static_cast<int>(x1), static_cast<int>(y1), static_cast<int>(ceilf(x2)), static_cast<int>(ceilf(y2)));
}

void ClearClip()
{
    SetDrawArea(0, 0, WINDOW_W, WINDOW_H);
}

//! 縦のグラデーションで四角を塗る
void FillGradient(float x1, float y1, float x2, float y2, unsigned int top, unsigned int bottom)
{
    constexpr int STEPS = 48;
    const float   h     = (y2 - y1) / STEPS;
    for(int i = 0; i < STEPS; ++i) {
        const float t = static_cast<float>(i) / (STEPS - 1);
        DrawBoxAA(x1, y1 + h * i, x2, y1 + h * (i + 1) + 1.0f, LerpColor(top, bottom, t), TRUE);
    }
}

//! とがった形(星・手裏剣・爆発)を塗る
void FillStarShape(float cx, float cy, float r_out, float r_in, int points, float rot, unsigned int color)
{
    const float step = DX_TWO_PI_F / points;
    for(int k = 0; k < points; ++k) {
        const float a  = rot + step * k - DX_PI_F * 0.5f;
        const float ox = cx + cosf(a) * r_out, oy = cy + sinf(a) * r_out;
        const float l = a - step * 0.5f, r = a + step * 0.5f;
        DrawTriangleAA(cx, cy, cx + cosf(l) * r_in, cy + sinf(l) * r_in, ox, oy, color, TRUE);
        DrawTriangleAA(cx, cy, ox, oy, cx + cosf(r) * r_in, cy + sinf(r) * r_in, color, TRUE);
    }
}

//! 盾の形を塗る(上が四角、下がとがった形)
void FillShield(float cx, float cy, float w, float h, unsigned int color)
{
    const float hw    = w * 0.5f;
    const float top   = cy - h * 0.5f;
    const float waist = top + h * 0.55f;
    DrawBoxAA(cx - hw, top, cx + hw, waist, color, TRUE);
    DrawQuadrangleAA(cx - hw, waist - 1.0f, cx + hw, waist - 1.0f, cx + hw * 0.55f, top + h * 0.85f, cx - hw * 0.55f, top + h * 0.85f, color, TRUE);
    DrawTriangleAA(cx - hw * 0.55f, top + h * 0.85f - 1.0f, cx + hw * 0.55f, top + h * 0.85f - 1.0f, cx, top + h, color, TRUE);
}

//! 正面から見た握り拳を描く(指の付け根がこちらを向いた形)。u は 1 単位の大きさ(拳の幅がおよそ 100 単位)
//! 暗いシルエットに、光るふちと光る線(しわ)を付けて、闘気をまとった拳に見せる
//! @param fill   拳の中の色(暗い色)
//! @param edge   ふち・しわの光の色
//! @param glow   外側ににじむ光の色
//! @param power  光の強さ(0〜1)
void DrawFist(float cx, float cy, float u, unsigned int fill, unsigned int edge, unsigned int glow, float power)
{
    // 拳の部品(四隅は丸める)。{左, 上, 右, 下, 丸み}
    struct Part
    {
        float x1, y1, x2, y2, r;
    };
    static const float knuckle_top[4] = {-42.0f, -47.0f, -46.0f, -40.0f};    // 指の付け根の高さ(人差し指〜小指で少しずらす)
    Part               parts[11];
    int                n = 0;
    parts[n++]           = {-30.0f, 40.0f, 30.0f, 88.0f, 6.0f};      // 手首
    parts[n++]           = {-48.0f, -22.0f, 48.0f, 48.0f, 20.0f};    // 手の甲
    for(int i = 0; i < 4; ++i) {
        const float x0 = -48.0f + 24.0f * i;
        parts[n++]     = {x0, knuckle_top[i], x0 + 24.0f, -2.0f, 11.0f};    // 指の付け根の列
        parts[n++]     = {x0, -10.0f, x0 + 24.0f, 22.0f, 9.0f};             // 折り曲げた指
    }
    parts[n++] = {-52.0f, 10.0f, 16.0f, 34.0f, 12.0f};    // 親指(指の前を横切る)

    auto draw = [&](const Part& p, float grow, unsigned int color) {
        DrawRoundRectAA(cx + (p.x1 - grow) * u,
                        cy + (p.y1 - grow) * u,
                        cx + (p.x2 + grow) * u,
                        cy + (p.y2 + grow) * u,
                        (p.r + grow) * u,
                        (p.r + grow) * u,
                        12,
                        color,
                        TRUE);
    };

    // 外側ににじむ光(2段)
    SetDrawBlendMode(DX_BLENDMODE_ADD, static_cast<int>(40.0f * power));
    for(int i = 0; i < n; ++i) draw(parts[i], 12.0f, glow);
    SetDrawBlendMode(DX_BLENDMODE_ADD, static_cast<int>(60.0f * power));
    for(int i = 0; i < n; ++i) draw(parts[i], 6.0f, glow);
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);

    // ふち → 中身の順に描くと、外側だけに細いふちが残る
    for(int i = 0; i < n; ++i) draw(parts[i], 2.2f, edge);
    for(int i = 0; i < n; ++i) draw(parts[i], 0.0f, fill);

    // しわを光る細い線で(指の間・折り曲げた指の上・親指の上)
    SetDrawBlendMode(DX_BLENDMODE_ADD, static_cast<int>(200.0f * power));
    const float th = std::max(1.6f * u, 1.0f);
    for(int i = 1; i < 4; ++i) {
        const float x = cx + (-48.0f + 24.0f * i) * u;
        DrawLineAA(x, cy + (knuckle_top[i] + 12.0f) * u, x, cy + 8.0f * u, edge, th);
    }
    DrawLineAA(cx - 40.0f * u, cy - 6.0f * u, cx + 42.0f * u, cy - 6.0f * u, edge, th);
    DrawLineAA(cx - 44.0f * u, cy + 10.0f * u, cx + 8.0f * u, cy + 10.0f * u, edge, th);
    DrawLineAA(cx - 22.0f * u, cy + 52.0f * u, cx + 22.0f * u, cy + 52.0f * u, edge, th);    // 手首の境目

    // 指の付け根のつや
    for(int i = 0; i < 4; ++i) {
        const float x = cx + (-36.0f + 24.0f * i) * u;
        DrawOvalAA(x, cy + (knuckle_top[i] + 8.0f) * u, 5.0f * u, 2.2f * u, 12, edge, TRUE);
    }
    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
}

//! 上向き(dir = -1) / 下向き(dir = +1) の三角を、ふち付きで描く
void DrawArrow(float cx, float cy, float size, int dir, unsigned int color)
{
    const float hw  = size;
    const float hh  = size * 0.7f;
    const float tip = cy + hh * dir;
    const float bas = cy - hh * dir;
    const float e   = 2.0f;
    DrawTriangleAA(cx, tip + e * dir, cx - hw - e, bas - e * dir, cx + hw + e, bas - e * dir, GetColor(20, 14, 30), TRUE);
    DrawTriangleAA(cx, tip, cx - hw, bas, cx + hw, bas, color, TRUE);
}

//! 名前の帯の左に出すエンブレム
void DrawEmblem(Motif motif, float cx, float cy, float size, float time, const CardTheme& theme)
{
    const unsigned int dark = GetColor(20, 14, 30);
    switch(motif) {
    case Motif::Magic:
        // 星(ゆっくり回る)
        FillStarShape(cx, cy, size * 0.62f, size * 0.62f + 2.0f, 5, time * 0.6f, dark);
        FillStarShape(cx, cy, size * 0.52f, size * 0.22f, 5, time * 0.6f, theme.light_);
        break;
    case Motif::Power:
        // 爆発のマーク
        FillStarShape(cx, cy, size * 0.62f, size * 0.36f, 8, 0.0f, dark);
        FillStarShape(cx, cy, size * 0.52f, size * 0.28f, 8, 0.0f, theme.light_);
        FillStarShape(cx, cy, size * 0.26f, size * 0.14f, 8, DX_PI_F / 8, GetColor(255, 255, 255));
        break;
    case Motif::Knight:
        // 十字の入った盾
        FillShield(cx, cy, size * 0.9f + 4.0f, size + 4.0f, dark);
        FillShield(cx, cy, size * 0.9f, size, theme.accent_);
        DrawBoxAA(cx - size * 0.07f, cy - size * 0.36f, cx + size * 0.07f, cy + size * 0.30f, GetColor(255, 255, 255), TRUE);
        DrawBoxAA(cx - size * 0.28f, cy - size * 0.14f, cx + size * 0.28f, cy - size * 0.01f, GetColor(255, 255, 255), TRUE);
        break;
    case Motif::Ninja:
        // 手裏剣(回る)
        FillStarShape(cx, cy, size * 0.62f, size * 0.24f, 4, time * 3.0f, dark);
        FillStarShape(cx, cy, size * 0.54f, size * 0.16f, 4, time * 3.0f, GetColor(200, 210, 215));
        DrawCircleAA(cx, cy, size * 0.09f, 12, dark, TRUE);
        break;
    case Motif::Random:
        // 丸い札(中の「？」は文字なので、呼んだ側がフォントで描く)
        DrawCircleAA(cx, cy, size * 0.5f + 2.0f, 32, dark, TRUE);
        DrawCircleAA(cx, cy, size * 0.5f, 32, GetRandomCycleColor(time), TRUE);
        break;
    }
}

//! 「？」を (cx, cy) が真ん中になるように描く(DrawMotif から使う)
void DrawQuestion(float cx, float cy, unsigned int color, int font, unsigned int edge = 0)
{
    if(font == -1)
        return;
    const char* text = u8"？";
    const float w    = static_cast<float>(GetDrawStringWidthToHandle(text, static_cast<int>(strlen(text)), font));
    const float h    = static_cast<float>(GetFontSizeToHandle(font));
    DrawStringFToHandle(cx - w * 0.5f, cy - h * 0.5f, text, color, font, edge);
}

//! モデルの後ろに出す飾り(枠の真ん中の部分)
//! @param big_font   ランダムの大きな「？」のフォント
//! @param small_font ランダムの昇っていく小さな「？」のフォント
void DrawMotif(const CardTheme& theme, const CardRect& r, const Layout& l, float time, float power, int big_font, int small_font)
{
    const float cx    = r.cx();
    const float mid_t = r.top_ + l.S(PLATE_BOTTOM);
    const float mid_b = r.top_ + l.S(INFO_TOP);
    const float cy    = (mid_t + mid_b) * 0.5f + l.S(14.0f);

    switch(theme.motif_) {
    case Motif::Magic:
        {
            // 2.4 秒ごとに魔法陣が「発動」する: 一瞬ふくらんで強く光り、光の輪が外へ広がり、光の柱が立つ
            const float cast_p = fmodf(time, 2.4f);
            const float cast   = cast_p < 0.7f ? cast_p / 0.7f : -1.0f;                                // 発動中 0→1
            const float burst  = cast >= 0.0f ? sinf(std::min(cast * 2.0f, 1.0f) * DX_PI_F) : 0.0f;    // 前半でふくらんで戻る

            if(cast >= 0.0f) {
                // 光の柱(魔法陣の中心から上へ)
                const float fade = 1.0f - cast;
                SetAdd(0.35f * fade * power);
                const float pw = l.S(30.0f) * (0.6f + 0.4f * fade);
                DrawQuadrangleAA(cx - pw, cy, cx + pw, cy, cx + pw * 0.4f, mid_t, cx - pw * 0.4f, mid_t, theme.light_, TRUE);
                ResetBlend();
            }

            // 魔法陣(外の輪と内の輪が逆に回る)
            const float rad = l.S(92.0f) * (1.0f + 0.07f * burst);
            SetAdd((0.45f + 0.4f * burst) * power);
            DrawCircleAA(cx, cy, rad, 64, theme.accent_, FALSE, l.S(3.0f));
            DrawCircleAA(cx, cy, rad * 0.86f, 64, theme.accent_, FALSE, l.S(1.5f));
            DrawCircleAA(cx, cy, rad * 0.55f, 48, theme.light_, FALSE, l.S(2.0f));
            for(int tri = 0; tri < 2; ++tri) {
                const float base = time * 0.4f + DX_PI_F * tri;
                float       x[3], y[3];
                for(int k = 0; k < 3; ++k) {
                    const float a = base + DX_TWO_PI_F * k / 3.0f;
                    x[k]          = cx + cosf(a) * rad * 0.86f;
                    y[k]          = cy + sinf(a) * rad * 0.86f;
                }
                DrawTriangleAA(x[0], y[0], x[1], y[1], x[2], y[2], theme.accent_, FALSE, l.S(1.5f));
            }
            // 輪の上を回る光の粒
            for(int k = 0; k < 8; ++k) {
                const float a = -time * 0.7f + DX_TWO_PI_F * k / 8.0f;
                DrawCircleAA(cx + cosf(a) * rad * 0.93f, cy + sinf(a) * rad * 0.93f, l.S(3.0f), 12, theme.light_, TRUE);
            }
            // 発動の時に外へ広がる光の輪(2重)と、輪から飛び出す光の粒
            if(cast >= 0.0f) {
                for(int ring = 0; ring < 2; ++ring) {
                    const float k = std::clamp(cast * 1.4f - ring * 0.3f, 0.0f, 1.0f);
                    if(k <= 0.0f || k >= 1.0f)
                        continue;
                    SetAdd(0.6f * (1.0f - k) * power);
                    DrawCircleAA(cx, cy, rad * (1.0f + 0.7f * EaseOut(k)), 64, ring == 0 ? theme.light_ : theme.accent_, FALSE, l.S(2.5f) * (1.0f - k) + 1.0f);
                }
                for(int k = 0; k < 10; ++k) {
                    const float a  = DX_TWO_PI_F * k / 10.0f + 0.2f;
                    const float d  = rad * (1.0f + 0.5f * EaseOut(cast));
                    const float up = l.S(30.0f) * cast;    // 少し昇りながら散る
                    SetAdd(0.9f * (1.0f - cast) * power);
                    FillStarShape(cx + cosf(a) * d, cy + sinf(a) * d - up, l.S(4.0f), l.S(1.0f), 4, 0.0f, theme.light_);
                }
            }
            // 瞬く星(位置は番号から決める)
            for(int k = 0; k < 14; ++k) {
                const float sx    = r.left_ + r.w_ * fmodf(k * 0.618f + 0.11f, 1.0f);
                const float sy    = mid_t + (mid_b - mid_t) * fmodf(k * 0.377f + 0.07f, 1.0f);
                const float blink = 0.5f + 0.5f * sinf(time * 2.5f + k * 1.7f);
                SetAdd(0.8f * blink * power);
                FillStarShape(sx, sy, l.S(5.0f) * (0.6f + blink * 0.4f), l.S(1.2f), 4, 0.0f, theme.light_);
            }
            ResetBlend();
            break;
        }
    case Motif::Power:
        {
            // 中心から広がる集中線(太い線と細い線を交互に。逆向きにゆっくり回す2層)
            for(int layer = 0; layer < 2; ++layer) {
                const int   count = layer == 0 ? 16 : 24;
                const float rot   = time * (layer == 0 ? 0.12f : -0.08f);
                const float width = DX_TWO_PI_F / (layer == 0 ? 40.0f : 120.0f);
                SetAdd((layer == 0 ? 0.13f : 0.10f) * power);
                for(int k = 0; k < count; ++k) {
                    const float a0  = DX_TWO_PI_F * k / count + rot;
                    const float len = r.h_;
                    DrawTriangleAA(
                        cx, cy, cx + cosf(a0) * len, cy + sinf(a0) * len, cx + cosf(a0 + width) * len, cy + sinf(a0 + width) * len, theme.light_, TRUE);
                }
            }
            ResetBlend();

            // 中心の熱い光(拳の後ろ)
            for(int k = 3; k >= 1; --k) {
                SetAdd(0.10f * power);
                DrawCircleAA(cx, cy - l.S(4.0f), l.S(26.0f * k), 40, theme.accent_, TRUE);
            }
            ResetBlend();

            // 拳(1.8 秒ごとに、引いて → 手前へ突き出す)
            {
                const float cycle = 1.8f;
                const float p     = fmodf(time, cycle);
                float       scale = 1.0f;
                if(p < 0.12f)
                    scale = 0.85f + 0.35f * (p / 0.12f);    // 突き出す
                else if(p < 0.5f)
                    scale = 1.2f - 0.2f * EaseOut((p - 0.12f) / 0.38f);    // 少し戻る
                else if(p > cycle - 0.3f)
                    scale = 1.0f - 0.15f * ((p - (cycle - 0.3f)) / 0.3f);                       // ためる
                const float impact = (p >= 0.12f && p < 0.6f) ? (p - 0.12f) / 0.48f : -1.0f;    // 当たった後 0→1
                const float shake  = (impact >= 0.0f && impact < 0.4f) ? sinf(time * 70.0f) * l.S(2.5f) * (1.0f - impact / 0.4f) : 0.0f;

                const float fx = cx + shake;
                const float fy = cy - l.S(4.0f);
                const float u  = l.S(1.1f) * scale;

                // 当たった時の衝撃波(2重の輪)
                if(impact >= 0.0f) {
                    for(int ring = 0; ring < 2; ++ring) {
                        const float k = std::clamp(impact * 1.3f - ring * 0.25f, 0.0f, 1.0f);
                        if(k <= 0.0f || k >= 1.0f)
                            continue;
                        const float rad = u * (55.0f + 100.0f * EaseOut(k));
                        SetAdd(0.55f * (1.0f - k) * power);
                        DrawCircleAA(fx, fy, rad, 56, ring == 0 ? theme.light_ : theme.accent_, FALSE, l.S(3.0f) * (1.0f - k) + 1.0f);
                    }
                    ResetBlend();
                }

                // 暗いシルエットに光るふち(選ばれていない時は光を弱める)
                const unsigned int fill = LerpColor(theme.bottom_, GetColor(0, 0, 0), 0.35f);
                const unsigned int edge = LerpColor(theme.light_, GetColor(255, 255, 255), 0.25f);
                DrawFist(fx, fy, u, fill, LerpColor(theme.bottom_, edge, 0.4f + 0.6f * power), theme.accent_, 0.35f + 0.65f * power);
            }

            // 足元から立ちのぼる闘気(揺らめく炎)
            const int   flame_count = 9;
            const float flame_w     = r.w_ / (flame_count - 1);
            for(int layer = 0; layer < 2; ++layer) {
                SetAdd((layer == 0 ? 0.30f : 0.40f) * power + 0.05f);
                for(int k = 0; k < flame_count; ++k) {
                    const float bx     = r.left_ + flame_w * k;
                    const float flick  = 0.5f + 0.5f * sinf(time * (6.0f + k % 3) + k * 1.7f);
                    const float height = l.S(layer == 0 ? 34.0f + 26.0f * flick : 18.0f + 14.0f * flick);
                    const float half   = flame_w * (layer == 0 ? 0.62f : 0.36f);
                    const float sway   = sinf(time * 3.0f + k) * l.S(5.0f);
                    DrawTriangleAA(bx - half, mid_b, bx + half, mid_b, bx + sway, mid_b - height, layer == 0 ? theme.accent_ : theme.light_, TRUE);
                }
            }
            // 舞い上がる火の粉(細い光の線)
            for(int k = 0; k < 14; ++k) {
                const float speed = 0.45f + 0.15f * (k % 3);
                const float t     = fmodf(time * speed + k * 0.618f, 1.0f);    // 0(下)→1(上)
                const float px    = r.left_ + r.w_ * fmodf(k * 0.377f + 0.05f, 1.0f) + sinf(time * 2.0f + k) * l.S(8.0f);
                const float py    = mid_b - (mid_b - mid_t) * t;
                SetAdd(0.8f * power * sinf(t * DX_PI_F) + 0.05f);
                DrawLineAA(px, py, px, py + l.S(7.0f), theme.light_, l.S(1.5f));
            }
            ResetBlend();
            break;
        }
    case Motif::Knight:
        {
            const float scy = cy - l.S(6.0f);    // 盾の中心
            const float sw  = l.S(140.0f);       // 盾の幅
            const float sh  = l.S(176.0f);       // 盾の高さ

            // 盾の後ろでゆっくり回る後光
            SetAdd(0.16f * power);
            for(int k = 0; k < 12; ++k) {
                const float a0  = DX_TWO_PI_F * k / 12.0f + time * 0.25f;
                const float a1  = a0 + DX_TWO_PI_F / 40.0f;
                const float len = r.h_;
                DrawTriangleAA(cx, scy, cx + cosf(a0) * len, scy + sinf(a0) * len, cx + cosf(a1) * len, scy + sinf(a1) * len, theme.accent_, TRUE);
            }
            ResetBlend();

            // 大きな盾の紋章を薄く(ゆっくり明るさが脈打つ)
            const float breath = 0.5f + 0.5f * sinf(time * 1.6f);
            SetAlpha(0.22f + 0.12f * power + 0.06f * breath * power);
            FillShield(cx, scy, sw, sh, theme.accent_);
            SetAlpha(0.5f);
            FillShield(cx, scy, l.S(126.0f), l.S(160.0f), theme.bottom_);
            ResetBlend();
            // 中の十字
            SetAlpha(0.20f + 0.12f * power);
            DrawBoxAA(cx - l.S(9.0f), cy - l.S(74.0f), cx + l.S(9.0f), cy + l.S(52.0f), theme.accent_, TRUE);
            DrawBoxAA(cx - l.S(46.0f), cy - l.S(38.0f), cx + l.S(46.0f), cy - l.S(20.0f), theme.accent_, TRUE);
            ResetBlend();

            // 盾の上を斜めに走る光の筋(2.6 秒ごと)。盾の形からはみ出さないように、横1列ずつ盾の幅で切って描く
            const float cycle = fmodf(time, 2.6f) / 0.9f;    // 0→1 の間だけ走る
            if(cycle < 1.0f) {
                const float top    = scy - sh * 0.5f;
                const float slope  = 0.45f;    // 縦に1進むと、横に何ずれるか
                const float band_w = l.S(22.0f);
                const float x0     = cx - sw * 0.5f - sh * slope - band_w + (sw + sh * slope + band_w * 2.0f) * cycle;
                const float step   = std::max(l.S(2.0f), 1.0f);
                SetAdd(0.55f * power);
                for(float y = top; y < top + sh; y += step) {
                    // 盾の高さ y での半分の幅(FillShield と同じ形)
                    const float v  = (y - top) / sh;
                    const float hw = sw * 0.5f * (v < 0.55f ? 1.0f : v < 0.85f ? 1.0f - (v - 0.55f) / 0.30f * 0.45f : 0.55f * (1.0f - (v - 0.85f) / 0.15f));
                    const float bx = x0 + (y - top) * slope;
                    const float l0 = std::max(bx, cx - hw);
                    const float r0 = std::min(bx + band_w, cx + hw);
                    if(l0 < r0)
                        DrawBoxAA(l0, y, r0, y + step, theme.light_, TRUE);
                }
                ResetBlend();
            }

            // 上から差す光(左右にゆっくり揺れる)
            SetAdd(0.10f * power);
            const float sway = sinf(time * 0.8f) * l.S(14.0f);
            DrawQuadrangleAA(cx - l.S(30.0f) + sway, mid_t, cx + l.S(30.0f) + sway, mid_t, cx + l.S(90.0f), mid_b, cx - l.S(90.0f), mid_b, theme.light_, TRUE);
            ResetBlend();

            // 舞い上がる金の粒(下から上へゆらゆら昇って消える)
            for(int k = 0; k < 12; ++k) {
                const float speed = 0.18f + 0.06f * (k % 3);
                const float t     = fmodf(time * speed + k * 0.618f, 1.0f);    // 0(下)→1(上)
                const float px    = r.left_ + r.w_ * fmodf(k * 0.377f + 0.1f, 1.0f) + sinf(time * 1.5f + k) * l.S(6.0f);
                const float py    = mid_b - (mid_b - mid_t) * t;
                SetAdd(0.7f * power * sinf(t * DX_PI_F));
                DrawCircleAA(px, py, l.S(1.6f + 0.8f * (k % 2)), 8, theme.accent_, TRUE);
            }
            ResetBlend();
            break;
        }
    case Motif::Ninja:
        {
            // 2.2 秒ごとに大きな一太刀: 右上から左下へ一瞬で斬り抜け、光の筋が残って消える。斬った瞬間に月が光る
            const float slash_p = fmodf(time, 2.2f);
            const float draw_t  = 0.10f;                                      // 斬り抜けるまでの時間
            const float slash   = slash_p < 0.6f ? slash_p / 0.6f : -1.0f;    // 斬撃の演出中 0→1
            const float flash   = slash >= 0.0f ? std::max(1.0f - (slash_p - draw_t) / 0.25f, 0.0f) * (slash_p >= draw_t ? 1.0f : slash_p / draw_t) : 0.0f;

            // 大きな月
            const float mx = r.right_ - l.S(66.0f);
            const float my = mid_t + l.S(62.0f);
            SetAlpha(0.35f + 0.2f * power);
            DrawCircleAA(mx, my, l.S(48.0f), 48, GetColor(230, 225, 190), TRUE);
            ResetBlend();
            if(flash > 0.0f) {
                SetAdd(0.45f * flash * power);
                DrawCircleAA(mx, my, l.S(48.0f + 10.0f * flash), 48, GetColor(255, 250, 220), TRUE);
                ResetBlend();
            }

            // 大きな一太刀
            if(slash >= 0.0f) {
                const float x_s  = r.right_ + l.S(10.0f);    // 斬り始め(右上の外)
                const float y_s  = mid_t + l.S(10.0f);
                const float x_e  = r.left_ - l.S(10.0f);    // 斬り終わり(左下の外)
                const float y_e  = mid_b - l.S(30.0f);
                const float grow = std::min(slash_p / draw_t, 1.0f);    // 線が伸びる
                const float fade = slash_p < draw_t ? 1.0f : 1.0f - (slash_p - draw_t) / (0.6f - draw_t);
                const float x1   = x_s + (x_e - x_s) * EaseOut(grow);
                const float y1   = y_s + (y_e - y_s) * EaseOut(grow);
                // 外側の色付きの光 → 白い芯
                SetAdd(0.45f * fade * power);
                DrawLineAA(x_s, y_s, x1, y1, theme.accent_, l.S(9.0f) * fade + 1.0f);
                SetAdd(0.95f * fade * power);
                DrawLineAA(x_s, y_s, x1, y1, GetColor(255, 255, 255), l.S(2.5f) * fade + 0.5f);
                ResetBlend();
            }
            // 斬った瞬間、枠全体を一瞬白く
            if(flash > 0.0f) {
                SetAdd(0.18f * flash * power);
                DrawBoxAA(r.left_, mid_t, r.right_, mid_b, theme.accent_, TRUE);
                ResetBlend();
            }
            // 月の手前を流れる斬撃の線(右上から左下へ)
            SetAdd(0.35f * power + 0.08f);
            for(int k = 0; k < 6; ++k) {
                const float span = r.w_ + r.h_;
                const float pos  = fmodf(time * l.S(260.0f) + k * span / 6.0f, span) - r.h_ * 0.3f;
                const float len  = l.S(70.0f + 25.0f * (k % 3));
                const float x0   = r.right_ - pos * 0.7f;
                const float y0   = mid_t + pos * 0.5f;
                DrawLineAA(x0, y0, x0 - len * 0.7f, y0 + len * 0.5f, theme.accent_, l.S(1.5f + (k % 2)));
            }
            ResetBlend();
            // 足元の竹林のシルエット
            SetAlpha(0.55f);
            for(int k = 0; k < 5; ++k) {
                const float bx = r.left_ + r.w_ * (0.08f + 0.21f * k);
                const float bh = l.S(56.0f + 28.0f * ((k * 7) % 3));
                DrawBoxAA(bx, mid_b - bh, bx + l.S(6.0f), mid_b, GetColor(10, 24, 18), TRUE);
                for(float y = mid_b - bh + l.S(16.0f); y < mid_b; y += l.S(22.0f)) {
                    DrawBoxAA(bx - l.S(1.0f), y, bx + l.S(7.0f), y + l.S(2.0f), GetColor(4, 12, 8), TRUE);
                }
            }
            ResetBlend();
            break;
        }
    case Motif::Random:
        {
            // モデルは出さず、真ん中に大きな「？」。色はキャラクターの色を順に回り、ふわふわ上下する
            const unsigned int cycle = GetRandomCycleColor(time);
            const float        qy    = cy - l.S(26.0f);    // 「？」の真ん中(フォントの字が下寄りに出るので、飾りの中心より上げる)

            // 後ろの光(今の色でにじませる)
            for(int k = 3; k >= 1; --k) {
                SetAdd(0.10f * power);
                DrawCircleAA(cx, qy, l.S(28.0f * k), 40, cycle, TRUE);
            }
            ResetBlend();

            // 昇っていく小さな「？」
            for(int k = 0; k < 8; ++k) {
                const float speed = 0.16f + 0.05f * (k % 3);
                const float t     = fmodf(time * speed + k * 0.618f, 1.0f);    // 0(下)→1(上)
                const float px    = r.left_ + r.w_ * fmodf(k * 0.377f + 0.1f, 1.0f) + sinf(time * 1.3f + k) * l.S(8.0f);
                const float py    = mid_b - (mid_b - mid_t) * t;
                SetAlpha(0.45f * power * sinf(t * DX_PI_F));
                DrawQuestion(px, py, theme.accent_, small_font);
            }
            ResetBlend();

            // 大きな「？」
            const float bob = sinf(time * 2.2f) * l.S(5.0f);
            SetAlpha(0.55f + 0.45f * power);
            DrawQuestion(cx, qy + bob, LerpColor(cycle, GetColor(255, 255, 255), 0.35f), big_font, GetColor(20, 14, 30));
            ResetBlend();
            break;
        }
    }
}

//! 枠のふち(キャラクターごとに形を変える)
void DrawCardFrame(const CardTheme& theme, const CardRect& r, const Layout& l, bool focused)
{
    const unsigned int line = focused ? theme.accent_ : LerpColor(theme.accent_, GetColor(60, 60, 60), 0.4f);
    const float        t    = l.S(focused ? 3.0f : 2.0f);
    DrawBoxAA(r.left_ + t * 0.5f, r.top_ + t * 0.5f, r.right_ - t * 0.5f, r.bottom_ - t * 0.5f, line, FALSE, t);

    switch(theme.motif_) {
    case Motif::Magic:
        {
            // 四隅に小さな星
            const float s = l.S(7.0f);
            FillStarShape(r.left_, r.top_, s, s * 0.3f, 4, 0.0f, theme.light_);
            FillStarShape(r.right_, r.top_, s, s * 0.3f, 4, 0.0f, theme.light_);
            FillStarShape(r.left_, r.bottom_, s, s * 0.3f, 4, 0.0f, theme.light_);
            FillStarShape(r.right_, r.bottom_, s, s * 0.3f, 4, 0.0f, theme.light_);
            break;
        }
    case Motif::Power:
        {
            // 四隅を太い L 字で押さえる(力強さを出す)
            const float len   = l.S(30.0f);
            const float th    = l.S(5.0f);
            const float o     = l.S(3.0f);    // 枠の外へ少し出す
            const float xs[2] = {r.left_ - o, r.right_ + o};
            const float ys[2] = {r.top_ - o, r.bottom_ + o};
            for(int ix = 0; ix < 2; ++ix) {
                for(int iy = 0; iy < 2; ++iy) {
                    const float x  = xs[ix];
                    const float y  = ys[iy];
                    const float sx = ix == 0 ? 1.0f : -1.0f;    // 内側へ向かう向き
                    const float sy = iy == 0 ? 1.0f : -1.0f;
                    DrawBoxAA(std::min(x, x + sx * len), std::min(y, y + sy * th), std::max(x, x + sx * len), std::max(y, y + sy * th), line, TRUE);
                    DrawBoxAA(std::min(x, x + sx * th), std::min(y, y + sy * len), std::max(x, x + sx * th), std::max(y, y + sy * len), line, TRUE);
                }
            }
            break;
        }
    case Motif::Knight:
        {
            // 内側にもう1本の金の線と、四隅のひし形
            const float in = l.S(6.0f);
            DrawBoxAA(r.left_ + in, r.top_ + in, r.right_ - in, r.bottom_ - in, LerpColor(line, GetColor(0, 0, 0), 0.3f), FALSE, l.S(1.0f));
            const float d     = l.S(8.0f);
            const float xs[2] = {r.left_, r.right_};
            const float ys[2] = {r.top_, r.bottom_};
            for(float x : xs) {
                for(float y : ys) {
                    DrawQuadrangleAA(x, y - d, x + d, y, x, y + d, x - d, y, line, TRUE);
                }
            }
            break;
        }
    case Motif::Ninja:
        {
            // 角を斜めに切り落とした形(左上と右下)
            const float c = l.S(22.0f);
            DrawTriangleAA(r.left_ - 1.0f, r.top_ - 1.0f, r.left_ + c, r.top_ - 1.0f, r.left_ - 1.0f, r.top_ + c, GetColor(0, 0, 0), TRUE);
            DrawTriangleAA(r.right_ + 1.0f, r.bottom_ + 1.0f, r.right_ - c, r.bottom_ + 1.0f, r.right_ + 1.0f, r.bottom_ - c, GetColor(0, 0, 0), TRUE);
            DrawLineAA(r.left_ + c, r.top_ + t * 0.5f, r.left_ + t * 0.5f, r.top_ + c, line, t);
            DrawLineAA(r.right_ - c, r.bottom_ - t * 0.5f, r.right_ - t * 0.5f, r.bottom_ - c, line, t);
            break;
        }
    case Motif::Random:
        {
            // 四隅に、キャラクターの色を順に回る丸
            const float        d     = l.S(6.0f);
            const unsigned int c     = GetRandomCycleColor(static_cast<float>(GetNowCount()) * 0.001f);
            const float        xs[2] = {r.left_, r.right_};
            const float        ys[2] = {r.top_, r.bottom_};
            for(float x : xs) {
                for(float y : ys) {
                    DrawCircleAA(x, y, d, 16, c, TRUE);
                }
            }
            break;
        }
    }
}

//! 文字列を (cx, cy) が真ん中になるように描く
void DrawStringCenter(float cx, float cy, const char* text, unsigned int color, int font, unsigned int edge = 0)
{
    const float w = static_cast<float>(GetDrawStringWidthToHandle(text, static_cast<int>(strlen(text)), font));
    const float h = static_cast<float>(GetFontSizeToHandle(font));
    DrawStringFToHandle(cx - w * 0.5f, cy - h * 0.5f, text, color, font, edge);
}

//! 文字列を (x, cy) から右へ、縦の真ん中をそろえて描く
void DrawStringLeft(float x, float cy, const char* text, unsigned int color, int font, unsigned int edge = 0)
{
    const float h = static_cast<float>(GetFontSizeToHandle(font));
    DrawStringFToHandle(x, cy - h * 0.5f, text, color, font, edge);
}

//! 文字列を (x, cy) で終わるように(右寄せで)描く
void DrawStringRight(float x, float cy, const char* text, unsigned int color, int font, unsigned int edge = 0)
{
    const float w = static_cast<float>(GetDrawStringWidthToHandle(text, static_cast<int>(strlen(text)), font));
    DrawStringLeft(x - w, cy, text, color, font, edge);
}

//! UTF-8 の文字列を幅 max_w で折り返して描く。最初の行の縦の真ん中が cy。描いた行数を返す
int DrawStringWrap(float x, float cy, float max_w, float line_h, const char* text, unsigned int color, int font)
{
    auto char_len = [](unsigned char c) { return c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4; };

    const char* line_start = text;
    const char* p          = text;
    int         lines      = 0;
    std::string buf;
    while(*p) {
        // '\n' の所では必ず改行する(言葉の途中で折り返さないように、文章側で区切りを指定できる)
        if(*p == '\n') {
            buf.assign(line_start, p);
            DrawStringLeft(x, cy + line_h * lines, buf.c_str(), color, font);
            ++lines;
            line_start = ++p;
            continue;
        }
        const char* next = p + char_len(static_cast<unsigned char>(*p));
        const int   w    = GetDrawStringWidthToHandle(line_start, static_cast<int>(next - line_start), font);
        if(w > max_w && p != line_start) {
            buf.assign(line_start, p);
            DrawStringLeft(x, cy + line_h * lines, buf.c_str(), color, font);
            ++lines;
            line_start = p;
        }
        p = next;
    }
    if(p != line_start) {
        buf.assign(line_start, p);
        DrawStringLeft(x, cy + line_h * lines, buf.c_str(), color, font);
        ++lines;
    }
    return lines;
}

//! 日本語を表示するため、フォントは UTF-8 の文字列を受け取る設定にする(文字列は u8"..." で書く)
//! ※ キャラクターの表示名(CharacterData::name_)も UTF-8 なので、このフォントで描く
int CreateUtf8Font(int size, int thick, int edge)
{
    int font = CreateFontToHandle("Meiryo UI", size, thick, DX_FONTTYPE_ANTIALIASING_EDGE_8X8, -1, edge);
    if(font != -1) {
        SetFontCharCodeFormatToHandle(DX_CHARCODEFORMAT_UTF8, font);
    }
    return font;
}

void DeleteFont(int& font)
{
    if(font != -1) {
        DeleteFontToHandle(font);
        font = -1;
    }
}
}    // namespace

const std::array<PoittersPoint_CharacterSelect::SlotEntry, PoittersPoint_CharacterSelect::SLOT_COUNT>& PoittersPoint_CharacterSelect::GetLastEntries()
{
    return g_last_entries;
}

std::string PoittersPoint_CharacterSelect::GetSlotLabel(int slot, bool is_human)
{
    // 人間は枠の番号で 1P〜4P、CPU は CPU1〜CPU3(2〜4 番目の枠)
    return is_human ? std::to_string(slot + 1) + "P" : "CPU" + std::to_string(slot);
}

//! @brief 初期化
//! @return 初期化済み
bool PoittersPoint_CharacterSelect::Init()
{
    // 最初に1回動作する
    // ただし trueを返さなければ Initに何回も来る仕様。

    state_        = SelectState::SelectCharacter;
    focus_slot_   = 0;
    focus_button_ = BottomButton::Decide;
    back_popup_.Init();
    time_             = 0.0f;
    Background_image_ = LoadGraph("data/Game/Image/c_b_.png");    //　背景画像

    // 操作案内のキーの画像(矢印キーと Space。試合中の HUD と同じ形の画像で、tools/KeyImage/make_key_images.ps1 で作ったもの)
    {
        static const char* const names[GUIDE_KEY_COUNT] = {"Up", "Left", "Down", "Right", "Space"};
        for(int i = 0; i < GUIDE_KEY_COUNT; ++i) {
            const std::string base = std::string("data/Game/Image/Key/Key_") + names[i];
            guide_keys_[i].up_     = LoadGraph((base + ".png").c_str());
            guide_keys_[i].down_   = LoadGraph((base + "_Down.png").c_str());
        }
    }

    se_cursor_ = LoadSoundMem("data/Game/SE/CharacterSelect/Cursor.mp3");      // キャラ選択SE
    se_decide_ = LoadSoundMem("data/Game/SE/CharacterSelect/Decision.mp3");    // 決定SE

    // 文字の大きさは画面の大きさに合わせる(基準は 1280x720)
    {
        const float scale = std::min(WINDOW_W / 1280.0f, WINDOW_H / 720.0f);
        auto        size  = [scale](float v) { return static_cast<int>(v * scale); };
        font_button_      = CreateUtf8Font(size(30), 9, 4);    // ボタンの文字は太く、濃いふちを厚めに(明るい金色の上でも読めるように)
        font_guide_       = CreateUtf8Font(size(21), 9, 3);
        font_slot_        = CreateUtf8Font(size(22), 9, 2);
        font_name_        = CreateUtf8Font(size(27), 9, 3);
        font_tag_         = CreateUtf8Font(size(13), 7, 1);
        font_info_        = CreateUtf8Font(size(14), 5, 1);
        font_special_     = CreateUtf8Font(size(16), 9, 2);
        font_stamp_       = CreateUtf8Font(size(50), 9, 4);
        font_banner_      = CreateUtf8Font(size(64), 9, 5);
        font_random_      = CreateUtf8Font(size(150), 9, 5);
        font_random_s_    = CreateUtf8Font(size(26), 9, 0);
    }
    all_ready_time_ = 10.0f;

    // 3Dカメラ生成
    auto camera = Scene::Object::Create<Camera>();
    if(auto c = camera->GetComponent<ComponentCamera>()) {
        c->SetPositionAndTarget({0.0f, 0.0f, -30.0f}, {0.0f, 0.0f, 0.0f});
    }

    // 枠: 1P はキーボードの人間(最初は基準の騎士)、残りは CPU(キャラクターは最初はランダム)
    //  CPU の枠も1つずつ決定して READY にする(決めてもカーソルは移らないので、←→ か 1〜4 キーで枠を選ぶ)
    for(int i = 0; i < SLOT_COUNT; ++i) {
        Slot& slot        = slots_[i];
        slot.is_human_    = (i == 0);
        slot.chara_       = slot.is_human_ ? static_cast<int>(CharacterType::Knight) : GetRand(CHAR_COUNT - 1);
        slot.change_time_ = 10.0f;
        slot.change_dir_  = 0;
        slot.ready_       = false;
        slot.ready_time_  = 10.0f;
        slot.model_path_.clear();
        createSlotModel(i);
    }
    updateSlotModels();

    return true;
}

void PoittersPoint_CharacterSelect::playCursorSE()
{
    StopSoundMem(se_cursor_);
    PlaySoundMem(se_cursor_, DX_PLAYTYPE_BACK);
}

void PoittersPoint_CharacterSelect::changeCharacter(int slot, int dir)
{
    Slot& s        = slots_[slot];
    s.chara_       = (s.chara_ + dir + SELECT_COUNT) % SELECT_COUNT;    // 最後のキャラクターの次がランダム
    s.change_time_ = 0.0f;
    s.change_dir_  = dir;
    createSlotModel(slot);
    playCursorSE();
}

void PoittersPoint_CharacterSelect::setReady(int slot, bool ready)
{
    Slot& s = slots_[slot];
    if(s.ready_ == ready)
        return;
    s.ready_      = ready;
    s.ready_time_ = 0.0f;

    if(ready) {
        // 決めた時は決定音
        if(se_decide_ != -1) {
            StopSoundMem(se_decide_);
            PlaySoundMem(se_decide_, DX_PLAYTYPE_BACK);
        }
    }
    else {
        playCursorSE();
    }
}

int PoittersPoint_CharacterSelect::readyCount() const
{
    int count = 0;
    for(const auto& s : slots_) {
        if(s.ready_)
            ++count;
    }
    return count;
}

void PoittersPoint_CharacterSelect::createSlotModel(int slot)
{
    Slot& s = slots_[slot];

    // ランダムはモデルを出さない(枠の真ん中に大きな「？」を描く)
    if(s.chara_ == RANDOM_INDEX) {
        if(auto old = s.model_.lock()) {
            Scene::Object::Release(old);
        }
        s.model_.reset();
        s.model_path_.clear();
        return;
    }

    const auto& data = GetCharacterData(static_cast<CharacterType>(s.chara_));

    // モデルが同じ(今は全員 Player.mv1 の仮モデル)なら作り直さない
    if(!s.model_.expired() && s.model_path_ == data.model_path_)
        return;

    if(auto old = s.model_.lock()) {
        Scene::Object::Release(old);
    }

    // モデルと待機アニメーションはキャラクターのデータ(PoittersPoint_CharacterData.cpp)から取る
    auto obj = Scene::Object::Create<Object>("SelectModel" + std::to_string(slot + 1));
    obj->AddComponent<ComponentModel>(data.model_path_);
    if(auto model = obj->GetComponent<ComponentModel>()) {
        // 表示に使うのは待機アニメーションだけ
        std::vector<Animation::Desc> idle_anims;
        for(const auto& anim : data.anims_) {
            if(anim.name_ == "idle")
                idle_anims.push_back(anim);
        }
        model->SetAnimation(idle_anims);
        model->SetScaleAxisXYZ({MODEL_SCALE, MODEL_SCALE, MODEL_SCALE});
        model->PlayAnimation("idle", true);
    }
    s.model_      = obj;
    s.model_path_ = data.model_path_;
}

void PoittersPoint_CharacterSelect::updateSlotModels()
{
    const Layout l;
    for(int i = 0; i < SLOT_COUNT; ++i) {
        Slot& s   = slots_[i];
        auto  obj = s.model_.lock();
        if(!obj)
            continue;

        // 枠の足元の画面の位置 → 奥行き 0 の面の上のワールド座標
        const CardRect r  = GetCardRect(l, i);
        const float    sx = r.cx();
        const float    sy = r.top_ + l.S(MODEL_FEET_Y);
        const VECTOR   n  = ConvScreenPosToWorldPos(VGet(sx, sy, 0.0f));
        const VECTOR   f  = ConvScreenPosToWorldPos(VGet(sx, sy, 1.0f));
        float3         pos;
        if(fabsf(f.z - n.z) > 0.0001f && std::isfinite(n.x) && std::isfinite(f.x)) {
            const float t = -n.z / (f.z - n.z);
            pos           = {n.x + (f.x - n.x) * t, n.y + (f.y - n.y) * t, 0.0f};
        }
        else {
            // カメラの行列がまだ無い最初のフレーム用(カメラ (0, 0, -30)・画角 45 度の時の値)
            constexpr float WORLD_PER_PIXEL = 0.0345f;
            pos = {((sx - l.offset_x_) / l.scale_ - BASE_W * 0.5f) * WORLD_PER_PIXEL, (BASE_H * 0.5f - (sy - l.offset_y_) / l.scale_) * WORLD_PER_PIXEL, 0.0f};
        }

        // 切り替えた直後は、ぴょんと跳ねて1回転する
        const float t    = std::min(s.change_time_ / CHANGE_TIME, 1.0f);
        float       hop  = sinf(t * DX_PI_F) * 1.2f;
        const float spin = (1.0f - EaseOut(t)) * 360.0f * (s.change_dir_ >= 0 ? 1.0f : -1.0f);

        // READY にした瞬間は、大きく跳んで正面を向く(「決めた!」の動き)
        float yaw = MODEL_YAW;
        if(s.ready_) {
            const float rt  = std::min(s.ready_time_ / READY_JUMP_TIME, 1.0f);
            hop            += sinf(rt * DX_PI_F) * 2.6f;
            yaw             = MODEL_YAW * (1.0f - EaseOut(rt));    // 斜め → 正面
        }
        obj->SetTranslate({pos.x, pos.y + hop, pos.z});
        obj->SetRotationAxisXYZ({0.0f, yaw + spin, 0.0f});
    }
}

void PoittersPoint_CharacterSelect::Update()
{
    // 演出用の時間
    const float dt  = GetDeltaTime();
    time_          += dt;
    for(auto& s : slots_) {
        s.change_time_ += dt;
        s.ready_time_  += dt;
    }
    all_ready_time_ += dt;

    // タイトルに戻るかの確認を開いている間は、確認の操作だけを受け付ける
    if(back_popup_.IsOpen()) {
        if(back_popup_.Update(dt) == ConfirmPopup::Result::Yes) {
            Scene::Change(Scene::GetScene<PoittersPoint_Title>());
        }
        updateSlotModels();
        return;
    }

    const bool key_decide = Input::IsKeyDown(KEY_INPUT_SPACE) || Input::IsKeyDown(KEY_INPUT_RETURN);
    const bool key_cancel = Input::IsKeyDown(KEY_INPUT_BACK);

    // キャラクター選択中
    if(state_ == SelectState::SelectCharacter) {
        Slot& focus = slots_[focus_slot_];

        // BackSpace: 選んでいる枠が READY なら取り消す。そうでなければ「タイトルに戻りますか？」
        if(key_cancel) {
            if(focus.ready_) {
                setReady(focus_slot_, false);
            }
            else {
                openBackPopup();
            }
            updateSlotModels();
            return;
        }

        // ←→ で枠を選ぶ。「戻る」ボタンも含めて一周する: 戻る → 1P → CPU1 → CPU2 → CPU3 → 戻る
        // (1P で ← / CPU3 で → を押すと「戻る」へ。全員 READY を待たずにタイトルへ戻れるように)
        const bool key_left  = Input::IsKeyDown(KEY_INPUT_LEFT) || Input::IsKeyDown(KEY_INPUT_A);
        const bool key_right = Input::IsKeyDown(KEY_INPUT_RIGHT) || Input::IsKeyDown(KEY_INPUT_D);
        if((key_left && focus_slot_ == 0) || (key_right && focus_slot_ == SLOT_COUNT - 1)) {
            state_        = SelectState::FocusBackButton;
            focus_button_ = BottomButton::Back;
            playCursorSE();
            updateSlotModels();
            return;
        }
        if(key_left) {
            --focus_slot_;
            playCursorSE();
        }
        else if(key_right) {
            ++focus_slot_;
            playCursorSE();
        }
        // ↑↓ で選んでいる枠のキャラクターを切り替える(READY の枠は決めたので変えられない)
        else if(!focus.ready_ && (Input::IsKeyDown(KEY_INPUT_UP) || Input::IsKeyDown(KEY_INPUT_W))) {
            changeCharacter(focus_slot_, -1);
        }
        else if(!focus.ready_ && (Input::IsKeyDown(KEY_INPUT_DOWN) || Input::IsKeyDown(KEY_INPUT_S))) {
            changeCharacter(focus_slot_, +1);
        }
        // スペースキーで、選んでいる枠のキャラクターを決定 → READY!
        // 4人で遊ぶ時はそれぞれが自分の枠を決めるので、決めてもカーソルは他の枠へ移さない
        else if(key_decide && !focus.ready_) {
            setReady(focus_slot_, true);
        }

        //---------------------------------------------------------------
        // デバッグ操作(パッドをつなげない今、4人で遊ぶ時の動きを1つのキーボードで確かめるため)
        //  1〜4 : その番号の枠を操作する(その枠のプレイヤーのパッドで押したつもり)
        //  F7   : 選んでいる枠を 人間 ⇔ CPU に切り替える(1P の枠は必ず人間なので切り替えない)
        // @todo パッドで4人対戦にする時(ToDo A4)は、枠ごとのパッドの入力に置き換える
        //---------------------------------------------------------------
        static constexpr int DEBUG_SLOT_KEYS[SLOT_COUNT] = {KEY_INPUT_1, KEY_INPUT_2, KEY_INPUT_3, KEY_INPUT_4};
        for(int i = 0; i < SLOT_COUNT; ++i) {
            if(Input::IsKeyDown(DEBUG_SLOT_KEYS[i]) && focus_slot_ != i) {
                focus_slot_ = i;
                playCursorSE();
            }
        }
        // 1P の枠は必ず人間なので切り替えない(CPU は 2〜4 番目の枠だけ。CPU1〜CPU3)
        if(Input::IsKeyDown(KEY_INPUT_F7) && focus_slot_ != 0) {
            Slot& s     = slots_[focus_slot_];
            s.is_human_ = !s.is_human_;
            playCursorSE();
        }

        // 全員 READY になったら START ボタンへ
        if(isAllReady()) {
            state_          = SelectState::FocusDecideButton;
            focus_button_   = BottomButton::Decide;
            all_ready_time_ = 0.0f;
        }
    }

    // キャラクター選択の途中で「戻る」ボタンを選んでいる(1P の枠で ← / CPU3 の枠で → を押した時)
    else if(state_ == SelectState::FocusBackButton) {
        // → / ↑ / BackSpace: 1P の枠に戻る。←: 一周して右端の CPU3 の枠へ
        if(key_cancel || Input::IsKeyDown(KEY_INPUT_RIGHT) || Input::IsKeyDown(KEY_INPUT_D) || Input::IsKeyDown(KEY_INPUT_UP)
           || Input::IsKeyDown(KEY_INPUT_W)) {
            state_      = SelectState::SelectCharacter;
            focus_slot_ = 0;
            playCursorSE();
        }
        else if(Input::IsKeyDown(KEY_INPUT_LEFT) || Input::IsKeyDown(KEY_INPUT_A)) {
            state_      = SelectState::SelectCharacter;
            focus_slot_ = SLOT_COUNT - 1;
            playCursorSE();
        }
        // Space: タイトルに戻るかの確認
        else if(key_decide) {
            openBackPopup();
        }
    }

    // 全員 READY で、下のボタン(戻る / START)を選んでいる
    else if(state_ == SelectState::FocusDecideButton) {
        // BackSpace / ↑: 最後に決めた枠の READY を取り消して、キャラクター選択に戻る
        if(key_cancel || Input::IsKeyDown(KEY_INPUT_UP) || Input::IsKeyDown(KEY_INPUT_W)) {
            setReady(focus_slot_, false);
            state_ = SelectState::SelectCharacter;
            updateSlotModels();
            return;
        }

        // ←→ で「戻る」と「START」を選ぶ
        if((Input::IsKeyDown(KEY_INPUT_LEFT) || Input::IsKeyDown(KEY_INPUT_A)) && focus_button_ != BottomButton::Back) {
            focus_button_ = BottomButton::Back;
            playCursorSE();
        }
        if((Input::IsKeyDown(KEY_INPUT_RIGHT) || Input::IsKeyDown(KEY_INPUT_D)) && focus_button_ != BottomButton::Decide) {
            focus_button_ = BottomButton::Decide;
            playCursorSE();
        }

        // 「戻る」ボタン: タイトルに戻るかの確認
        if(focus_button_ == BottomButton::Back && key_decide) {
            openBackPopup();
        }
        // 「START」ボタン: ステージへ遷移！
        else if(key_decide) {
            // 選んだキャラクターと、人間 / CPU のどちらかを残す(Stage の Init で GetLastEntries から読む)
            // ランダムの枠は、ここで初めて本当のキャラクターを決める(セレクト画面では「？」のまま見せない)
            for(int i = 0; i < SLOT_COUNT; ++i) {
                const int chara             = (slots_[i].chara_ == RANDOM_INDEX) ? GetRand(CHAR_COUNT - 1) : slots_[i].chara_;
                g_last_entries[i].type_     = static_cast<CharacterType>(chara);
                g_last_entries[i].is_human_ = slots_[i].is_human_;
            }
            // 決定音があれば鳴らす
            if(se_decide_ != -1)
                PlaySoundMem(se_decide_, DX_PLAYTYPE_BACK);

            Scene::Change(Scene::GetScene<PoittersPoint_Stage>());
        }
    }

    updateSlotModels();
}

void PoittersPoint_CharacterSelect::Draw()
{
    // 1. 全画面背景画像
    if(Background_image_ != -1) {
        DrawExtendGraph(0, 0, WINDOW_W, WINDOW_H, Background_image_, TRUE);
    }

    // 2. 枠の背景と飾り(3Dモデルの後ろに描画)
    const Layout l;
    const bool   selecting = (state_ == SelectState::SelectCharacter);
    for(int i = 0; i < SLOT_COUNT; ++i) {
        const Slot&      slot    = slots_[i];
        const CardTheme& theme   = GetTheme(slot.chara_);
        const CardRect   r       = GetCardRect(l, i);
        const bool       focused = selecting && (i == focus_slot_);

        // 選んでいる枠の後ろに、キャラクターの色で光をにじませる
        if(focused) {
            const float pulse = 0.6f + 0.4f * sinf(time_ * 4.0f);
            for(int k = 1; k <= 4; ++k) {
                const float g = l.S(4.0f * k);
                SetAdd(0.10f * pulse);
                DrawRoundRectAA(r.left_ - g, r.top_ - g, r.right_ + g, r.bottom_ + g, g, g, 12, theme.accent_, TRUE);
            }
            ResetBlend();
        }

        // 背景のグラデーション
        FillGradient(r.left_, r.top_, r.right_, r.bottom_, theme.top_, theme.bottom_);

        // 飾りは枠からはみ出さないように切り取る
        SetClip(r.left_, r.top_, r.right_, r.bottom_);
        DrawMotif(theme, r, l, time_, (focused || slot.ready_) ? 1.0f : 0.6f, font_random_, font_random_s_);    // 決めた枠は明るいまま

        // 切り替えた直後は、モデルの所を白く光らせる
        const float t = slot.change_time_ / CHANGE_TIME;
        if(t < 1.0f) {
            SetAdd(0.45f * (1.0f - t));
            DrawBoxAA(r.left_, r.top_ + l.S(PLATE_BOTTOM), r.right_, r.top_ + l.S(INFO_TOP), LerpColor(theme.accent_, GetColor(255, 255, 255), 0.5f), TRUE);
            ResetBlend();
        }
        ClearClip();
    }
}

void PoittersPoint_CharacterSelect::LateDraw()
{
    const Layout       l;
    const bool         selecting = (state_ == SelectState::SelectCharacter);
    const unsigned int dark      = GetColor(20, 14, 30);

    // --- 枠の上の帯・名前・↑↓・性能表示・ふち(3Dモデルの手前に描画) ---
    for(int i = 0; i < SLOT_COUNT; ++i) {
        const Slot&        slot       = slots_[i];
        const CardTheme&   theme      = GetTheme(slot.chara_);
        const CardRect     r          = GetCardRect(l, i);
        const bool         focused    = selecting && (i == focus_slot_);
        const unsigned int slot_color = HUD::GetSlotColor(i);    // 1P 赤・2P 青・3P 黄・4P 緑(試合中の HUD と同じ)

        // ---- 一番上の帯: 1P / CPU1 ----
        const float head_b  = r.top_ + l.S(HEADER_BOTTOM);
        const float head_cy = (r.top_ + head_b) * 0.5f;
        FillGradient(r.left_, r.top_, r.right_, head_b, LerpColor(slot_color, GetColor(0, 0, 0), 0.15f), LerpColor(slot_color, GetColor(0, 0, 0), 0.55f));
        const std::string label = GetSlotLabel(i, slot.is_human_);
        DrawStringLeft(r.left_ + l.S(12.0f), head_cy, label.c_str(), GetColor(255, 255, 255), font_slot_, dark);
        // キャラクターを決めた枠は READY!
        const char*        state_text  = slot.ready_ ? "READY!" : slot.is_human_ ? "PLAYER" : "COM";
        const unsigned int state_color = slot.ready_ ? GetColor(255, 240, 120) : GetColor(235, 235, 245);
        DrawStringRight(r.right_ - l.S(12.0f), head_cy, state_text, state_color, font_tag_, dark);

        // ---- キャラクター名の帯(切り替えた時は、押した向きから滑り込む) ----
        const float plate_t  = head_b;
        const float plate_b  = r.top_ + l.S(PLATE_BOTTOM);
        const float plate_cy = (plate_t + plate_b) * 0.5f;
        FillGradient(
            r.left_, plate_t, r.right_, plate_b, LerpColor(theme.accent_, GetColor(255, 255, 255), 0.15f), LerpColor(theme.accent_, GetColor(0, 0, 0), 0.35f));
        DrawBoxAA(r.left_, plate_b - l.S(3.0f), r.right_, plate_b, LerpColor(theme.accent_, GetColor(0, 0, 0), 0.6f), TRUE);

        const float slide = (1.0f - EaseOut(slot.change_time_ / CHANGE_TIME)) * l.S(26.0f) * slot.change_dir_;
        SetClip(r.left_, plate_t, r.right_, plate_b - l.S(3.0f));
        DrawEmblem(theme.motif_, r.left_ + l.S(32.0f), plate_cy + slide, l.S(36.0f), time_, theme);
        if(slot.chara_ == RANDOM_INDEX) {
            DrawStringCenter(r.left_ + l.S(32.0f), plate_cy + slide, u8"？", GetColor(255, 255, 255), font_special_, dark);
        }
        const float name_x = r.left_ + l.S(60.0f);
        DrawStringLeft(name_x, plate_cy - l.S(2.0f) + slide, GetCharacterName(slot.chara_), GetColor(255, 255, 255), font_name_, dark);
        // タイプ表示は右下に小さく(名前と重ならないように)
        DrawStringRight(r.right_ - l.S(12.0f), plate_b - l.S(13.0f) + slide, theme.tag_, LerpColor(theme.accent_, GetColor(0, 0, 0), 0.7f), font_tag_);
        ClearClip();

        // ---- ↑↓ の矢印と、何番目のキャラクターかの点(READY の枠はキャラクターを変えられないので出さない) ----
        if(selecting && !slot.ready_) {
            const float model_t = plate_b;
            const float model_b = r.top_ + l.S(INFO_TOP);
            const float pressed = std::max(1.0f - slot.change_time_ / 0.15f, 0.0f);    // 押した直後だけ 1
            const float bob     = focused ? sinf(time_ * 5.0f) * l.S(2.5f) : 0.0f;
            for(int dir = -1; dir <= 1; dir += 2) {
                const bool         hit   = (slot.change_dir_ == dir) && pressed > 0.0f;
                const float        push  = hit ? l.S(4.0f) * pressed : 0.0f;
                const float        cy    = (dir < 0 ? model_t + l.S(16.0f) : model_b - l.S(16.0f)) + (bob + push) * dir;
                const unsigned int color = hit ? GetColor(255, 255, 255) : focused ? theme.light_ : LerpColor(theme.light_, GetColor(40, 40, 40), 0.5f);
                if(!focused)
                    SetAlpha(0.6f);
                DrawArrow(r.cx(), cy, l.S(focused ? 11.0f : 8.0f), dir, color);
                ResetBlend();
            }

            // 右端に縦に並ぶ点(今のキャラクターだけ光る)
            const float dot_x = r.right_ - l.S(14.0f);
            const float dot_h = l.S(14.0f);
            const float dot_y = (model_t + model_b) * 0.5f - dot_h * (SELECT_COUNT - 1) * 0.5f;
            for(int c = 0; c < SELECT_COUNT; ++c) {
                const bool on = (c == slot.chara_);
                DrawCircleAA(dot_x, dot_y + dot_h * c, l.S(on ? 4.5f : 3.0f), 16, on ? GetTheme(c).accent_ : GetColor(70, 70, 80), TRUE);
            }
        }

        // ---- 性能表示(下の半透明の板) ----
        const float info_t = r.top_ + l.S(INFO_TOP);
        SetAlpha(0.75f);
        DrawBoxAA(r.left_, info_t, r.right_, r.bottom_, GetColor(8, 8, 14), TRUE);
        ResetBlend();
        DrawBoxAA(r.left_ + l.S(12.0f), info_t, r.right_ - l.S(12.0f), info_t + l.S(2.0f), theme.accent_, TRUE);

        // 性能ゲージ(5 段階。3 の所の縦線が基準 = 騎士の体力 100・普通)
        static const char* stat_names[STAT_COUNT] = {u8"体力", u8"移動速度", u8"持ち上げ", u8"回避距離"};
        const float        row_h                  = l.S(19.0f);
        const float        label_x                = r.left_ + l.S(16.0f);
        const float        pip_x                  = r.left_ + l.S(96.0f);
        const float        pip_w                  = l.S(30.0f);
        for(int s = 0; s < STAT_COUNT; ++s) {
            const float cy = info_t + l.S(18.0f) + row_h * s;
            DrawStringLeft(label_x, cy, stat_names[s], GetColor(225, 225, 235), font_info_);
            // ランダムは性能が分からないので、ゲージの代わりに「？」を並べる
            if(slot.chara_ == RANDOM_INDEX) {
                for(int p = 0; p < 5; ++p) {
                    DrawStringCenter(pip_x + pip_w * (p + 0.5f), cy, u8"？", LerpColor(theme.accent_, GetColor(60, 60, 70), 0.4f), font_info_);
                }
                continue;
            }
            for(int p = 0; p < 5; ++p) {
                const float x1 = pip_x + pip_w * p;
                const bool  on = p < theme.stats_[s];
                // 平行四辺形のメモリ。右にいくほど明るく
                const unsigned int c = on ? LerpColor(theme.accent_, GetColor(255, 255, 255), p / 4.0f * 0.45f) : GetColor(46, 46, 58);
                DrawQuadrangleAA(x1 + l.S(5.0f),
                                 cy - l.S(5.0f),
                                 x1 + pip_w - l.S(2.0f),
                                 cy - l.S(5.0f),
                                 x1 + pip_w - l.S(6.0f),
                                 cy + l.S(5.0f),
                                 x1 + l.S(1.0f),
                                 cy + l.S(5.0f),
                                 c,
                                 TRUE);
            }
            // 基準の線(3 つ目と 4 つ目の間)
            const float base_x = pip_x + pip_w * 3.0f - l.S(1.5f);
            SetAlpha(0.7f);
            DrawLineAA(base_x, cy - l.S(8.0f), base_x - l.S(2.0f), cy + l.S(8.0f), GetColor(255, 255, 255), l.S(1.0f));
            ResetBlend();
        }

        // パッシブと必殺技(長い時は折り返す)
        const float text_x  = label_x + l.S(42.0f);
        const float text_w  = r.right_ - l.S(12.0f) - text_x;
        const float line_h  = l.S(17.0f);
        float       text_cy = info_t + l.S(18.0f) + row_h * static_cast<float>(STAT_COUNT) + l.S(6.0f);
        auto        badge   = [&](const char* name, float cy) {
            DrawRoundRectAA(label_x,
                            cy - l.S(8.0f),
                            label_x + l.S(36.0f),
                            cy + l.S(8.0f),
                            l.S(4.0f),
                            l.S(4.0f),
                            8,
                            LerpColor(theme.accent_, GetColor(0, 0, 0), 0.35f),
                            TRUE);
            DrawStringCenter(label_x + l.S(18.0f), cy, name, GetColor(255, 255, 255), font_tag_);
        };
        badge(u8"特性", text_cy);
        text_cy += line_h * DrawStringWrap(text_x, text_cy, text_w, line_h, theme.passive_, GetColor(255, 255, 255), font_info_) + l.S(4.0f);
        // 必殺技は、名前をキャラクターの色で目立たせ、次の行から説明
        badge(u8"必殺", text_cy);
        DrawStringLeft(text_x, text_cy, theme.special_name_, LerpColor(theme.accent_, GetColor(255, 255, 255), 0.45f), font_special_, dark);
        DrawStringWrap(text_x, text_cy + line_h, text_w, line_h, theme.special_desc_, GetColor(215, 215, 225), font_info_);

        // ---- READY! のスタンプと、決めた瞬間の光 ----
        drawReadyStamp(i);

        // ---- ふち ----
        DrawCardFrame(theme, r, l, focused || slot.ready_);

        // ---- 選んでいる枠の上に、上下に弾むカーソル(枠の色) ----
        if(focused) {
            const float bounce = fabsf(sinf(time_ * 5.0f)) * l.S(6.0f);
            const float ty     = r.top_ - l.S(8.0f) - bounce;
            const float hw     = l.S(12.0f);
            DrawTriangleAA(r.cx() - hw - 2.0f, ty - l.S(14.0f) - 2.0f, r.cx() + hw + 2.0f, ty - l.S(14.0f) - 2.0f, r.cx(), ty + 2.0f, dark, TRUE);
            DrawTriangleAA(r.cx() - hw, ty - l.S(14.0f), r.cx() + hw, ty - l.S(14.0f), r.cx(), ty, slot_color, TRUE);
        }
    }

    // --- 下のボタン(戻る / START) ---
    //  START は全員 READY になるまでは押せない(暗いまま、何人 READY かを出す)
    const bool all_ready = isAllReady();
    char       start_text[32];
    if(all_ready) {
        snprintf(start_text, sizeof(start_text), "START!");
    }
    else {
        snprintf(start_text, sizeof(start_text), "READY %d/%d", readyCount(), SLOT_COUNT);
    }
    // (どの枠が READY かは、まだ押せない START ボタンの中の目盛りで見せる)
    drawBottomButton(l.X(BACK_X), l.Y(BACK_Y), l.S(BACK_W), l.S(BACK_H), u8"戻る", !selecting && focus_button_ == BottomButton::Back, true, true);
    drawBottomButton(
        l.X(BUTTON_X), l.Y(BUTTON_Y), l.S(BUTTON_W), l.S(BUTTON_H), start_text, !selecting && focus_button_ == BottomButton::Decide, false, all_ready);

    drawGuide();

    // デバッグ操作の案内(右下。キャラクター選択中だけ)
    if(selecting) {
        const float x  = l.X(CARDS_LEFT + CARDS_WIDTH);
        const float cy = l.Y(BUTTON_Y + BUTTON_H * 0.5f);
        const float lh = l.S(16.0f);
        SetAlpha(0.75f);
        DrawStringRight(x, cy - lh * 0.5f, u8"[DEBUG] 1〜4 : 操作する枠", GetColor(200, 200, 210), font_tag_, dark);
        DrawStringRight(x, cy + lh * 0.5f, u8"F7 : 人間 / CPU 切り替え", GetColor(200, 200, 210), font_tag_, dark);
        ResetBlend();
    }

    // 全員 READY になった瞬間の帯
    drawAllReadyBanner();

    // 右上に BackSpace の案内(READY の枠を選んでいる時は取り消し)、一番手前に確認ポップアップ
    // (「戻る」ボタンを選んでいる時の BackSpace は、1P の枠に戻る)
    const char* hint = u8"タイトルへ";
    if(state_ == SelectState::FocusBackButton)
        hint = u8"枠に戻る";
    else if(!selecting || slots_[focus_slot_].ready_)
        hint = u8"取り消し";
    back_popup_.DrawBackHint(hint, CARDS_LEFT + CARDS_WIDTH, GUIDE_CY);    // 右端は枠の並びにそろえる
    back_popup_.Draw();
}

//! READY の枠に押すスタンプと、決めた瞬間の光・衝撃波
void PoittersPoint_CharacterSelect::drawReadyStamp(int slot) const
{
    const Layout       l;
    const Slot&        s          = slots_[slot];
    const CardRect     r          = GetCardRect(l, slot);
    const CardTheme&   theme      = GetTheme(s.chara_);
    const unsigned int dark       = GetColor(20, 14, 30);
    const unsigned int slot_color = HUD::GetSlotColor(slot);

    const float model_t = r.top_ + l.S(PLATE_BOTTOM);
    const float model_b = r.top_ + l.S(INFO_TOP);

    const char* text = "READY!";
    const float tw   = static_cast<float>(GetDrawStringWidthToHandle(text, static_cast<int>(strlen(text)), font_stamp_));
    const float th   = static_cast<float>(GetFontSizeToHandle(font_stamp_));
    const float cy   = model_b - l.S(44.0f);    // スタンプの縦の真ん中(モデルの足元あたり)
    // 「READY!」を少し傾けて描く。回転の中心は文字の真ん中(x, y がその中心の画面の位置)
    auto draw_text = [&](float x, unsigned int color, unsigned int edge, float sc) {
        DrawRotaStringFToHandle(x, cy, sc, sc, tw * 0.5f, th * 0.5f, -0.14, color, font_stamp_, edge, FALSE, text);
    };

    // 取り消した時: スタンプが少しふくらみながら消える
    if(!s.ready_) {
        const float k = s.ready_time_ / 0.18f;
        if(k >= 1.0f)
            return;
        SetAlpha(1.0f - k);
        draw_text(r.cx(), GetColor(255, 240, 120), dark, 1.0f + 0.25f * k);
        ResetBlend();
        return;
    }

    const float t = s.ready_time_;

    // 決めた瞬間: 枠全体を白く光らせる
    if(t < 0.35f) {
        SetAdd(0.75f * (1.0f - t / 0.35f));
        DrawBoxAA(r.left_, r.top_, r.right_, r.bottom_, LerpColor(theme.accent_, GetColor(255, 255, 255), 0.6f), TRUE);
        ResetBlend();
    }

    // 枠のふちから外へ広がる衝撃波(2重)
    for(int ring = 0; ring < 2; ++ring) {
        const float k = std::clamp((t - ring * 0.08f) / 0.45f, 0.0f, 1.0f);
        if(k <= 0.0f || k >= 1.0f)
            continue;
        const float g = l.S(4.0f + 34.0f * EaseOut(k));
        SetAdd(0.8f * (1.0f - k));
        DrawBoxAA(r.left_ - g, r.top_ - g, r.right_ + g, r.bottom_ + g, ring == 0 ? slot_color : theme.light_, FALSE, l.S(4.0f) * (1.0f - k) + 1.0f);
        ResetBlend();
    }

    // スタンプの後ろの帯(モデルの足元あたりを横切る。決めた瞬間に左右へ伸びる)
    const float band_k = EaseOut(std::min(t / 0.2f, 1.0f));
    const float band_h = l.S(46.0f);
    const float half_w = r.w_ * 0.5f * band_k;
    SetClip(r.left_, model_t, r.right_, model_b);
    SetAlpha(0.7f);
    DrawQuadrangleAA(r.cx() - half_w,
                     cy - band_h * 0.5f + l.S(6.0f),
                     r.cx() + half_w,
                     cy - band_h * 0.5f - l.S(6.0f),
                     r.cx() + half_w,
                     cy + band_h * 0.5f - l.S(6.0f),
                     r.cx() - half_w,
                     cy + band_h * 0.5f + l.S(6.0f),
                     LerpColor(slot_color, GetColor(0, 0, 0), 0.55f),
                     TRUE);
    ResetBlend();
    SetAdd(0.6f);
    DrawLineAA(r.cx() - half_w, cy - band_h * 0.5f + l.S(6.0f), r.cx() + half_w, cy - band_h * 0.5f - l.S(6.0f), slot_color, l.S(2.0f));
    DrawLineAA(r.cx() - half_w, cy + band_h * 0.5f + l.S(6.0f), r.cx() + half_w, cy + band_h * 0.5f - l.S(6.0f), slot_color, l.S(2.0f));
    ResetBlend();
    ClearClip();    // スタンプは押される前に大きく出るので、枠の外まで描く

    // 「READY!」のスタンプ: 大きく・薄い所から、少し行き過ぎて「ドン」と押される
    float scale = 1.0f;
    float alpha = 1.0f;
    if(t < READY_STAMP_TIME) {
        const float k = t / READY_STAMP_TIME;
        if(k < 0.6f) {
            const float a = k / 0.6f;
            scale         = 2.4f - 1.5f * a * a;    // 2.4 → 0.9
            alpha         = a;
        }
        else {
            const float a = (k - 0.6f) / 0.4f;
            scale         = 0.9f + 0.1f * EaseOut(a);    // 0.9 → 1.0 (押されて少し戻る)
        }
    }
    // 押された直後は小刻みに揺れる
    const float shake = (t > READY_STAMP_TIME * 0.6f && t < READY_STAMP_TIME * 0.6f + 0.15f) ? sinf(t * 90.0f) * l.S(3.0f) : 0.0f;
    // その後はゆっくり光が脈打つ
    const float glow = 0.5f + 0.5f * sinf(time_ * 3.0f + slot);

    SetAlpha(alpha);
    draw_text(r.cx() + shake, GetColor(255, 240, 120), dark, scale);
    ResetBlend();
    if(t >= READY_STAMP_TIME) {
        SetAdd(0.25f * glow);
        draw_text(r.cx(), GetColor(255, 255, 255), 0, scale);
        ResetBlend();
    }

    // 押された瞬間に飛び散る星
    const float burst = (t - READY_STAMP_TIME * 0.6f) / 0.4f;
    if(burst > 0.0f && burst < 1.0f) {
        for(int k = 0; k < 8; ++k) {
            const float a = DX_TWO_PI_F * k / 8.0f + 0.3f;
            const float d = l.S(40.0f + 60.0f * EaseOut(burst));
            SetAdd(1.0f - burst);
            const float sx = r.cx() + cosf(a) * d * 1.4f;
            const float sy = cy + sinf(a) * d * 0.7f;
            DrawCircleAA(sx, sy, l.S(4.0f) * (1.0f - burst) + 1.0f, 12, k % 2 ? slot_color : GetColor(255, 240, 120), TRUE);
        }
        ResetBlend();
    }
}

//! 全員 READY の間ずっと、画面の真ん中に出しておく「ALL READY!」の帯
//! 全員 READY になった瞬間に右から勢いよく入り、その後は帯に光が流れ続ける(READY を取り消すと消える)
void PoittersPoint_CharacterSelect::drawAllReadyBanner() const
{
    if(state_ != SelectState::FocusDecideButton)
        return;

    const Layout       l;
    const unsigned int dark  = GetColor(20, 14, 30);
    const float        t     = all_ready_time_;
    const float        in    = EaseOut(std::min(t / 0.22f, 1.0f));    // 右から入る
    const float        off   = l.S(BASE_W) * (1.0f - in);             // 帯の横のずれ
    const float        cy    = l.Y(CARD_TOP + CARD_HEIGHT * 0.42f);
    const float        h     = l.S(96.0f);
    const float        left  = l.X(0.0f);
    const float        right = l.X(BASE_W);

    // 帯(斜めの平行四辺形)。1P のキャラクターの色
    const CardTheme& theme = GetTheme(slots_[0].chara_);
    SetAlpha(0.85f);
    DrawQuadrangleAA(left + off - l.S(40.0f),
                     cy - h * 0.5f,
                     right + off + l.S(40.0f),
                     cy - h * 0.5f,
                     right + off,
                     cy + h * 0.5f,
                     left + off - l.S(80.0f),
                     cy + h * 0.5f,
                     LerpColor(theme.accent_, GetColor(0, 0, 0), 0.45f),
                     TRUE);
    ResetBlend();
    SetAdd(0.8f);
    DrawLineAA(left + off - l.S(40.0f), cy - h * 0.5f, right + off + l.S(40.0f), cy - h * 0.5f, GetColor(255, 240, 120), l.S(3.0f));
    DrawLineAA(left + off - l.S(80.0f), cy + h * 0.5f, right + off, cy + h * 0.5f, GetColor(255, 240, 120), l.S(3.0f));
    ResetBlend();

    // 入り終わった後は、帯の上を斜めの光が 2.2 秒ごとに左から右へ流れる(止まって見えないように)
    if(in >= 1.0f) {
        const float cycle = fmodf(t, 2.2f) / 1.0f;    // 0→1 の間だけ流れる
        if(cycle < 1.0f) {
            const float sw = l.S(70.0f);    // 光の幅
            const float sx = left - sw * 2.0f + (right - left + sw * 4.0f) * cycle;
            SetDrawArea(static_cast<int>(left), static_cast<int>(cy - h * 0.5f), static_cast<int>(ceilf(right)), static_cast<int>(ceilf(cy + h * 0.5f)));
            SetAdd(0.22f);
            DrawQuadrangleAA(
                sx, cy - h * 0.5f, sx + sw, cy - h * 0.5f, sx + sw - l.S(40.0f), cy + h * 0.5f, sx - l.S(40.0f), cy + h * 0.5f, GetColor(255, 245, 200), TRUE);
            ResetBlend();
            SetDrawArea(0, 0, WINDOW_W, WINDOW_H);
        }
    }

    // 文字(帯より少し遅れて、少し速く動く)。残っている間はゆっくり光が脈打つ
    const char* text = "ALL READY!";
    const float tw   = static_cast<float>(GetDrawStringWidthToHandle(text, static_cast<int>(strlen(text)), font_banner_));
    const float th   = static_cast<float>(GetFontSizeToHandle(font_banner_));
    const float tx   = l.X(BASE_W * 0.5f) - tw * 0.5f + off * 1.3f;
    DrawStringFToHandle(tx, cy - th * 0.5f, text, GetColor(255, 240, 120), font_banner_, dark);
    if(in >= 1.0f) {
        SetAdd(0.18f * (0.5f + 0.5f * sinf(time_ * 3.0f)));
        DrawStringFToHandle(tx, cy - th * 0.5f, text, GetColor(255, 255, 255), font_banner_);
        ResetBlend();
    }
}

//! 下のボタンを1つ描く
//! 「ALL READY!」の帯・READY! のスタンプと同じく、斜めの形 + 濃いふち + 下に厚み(押せそうな立体のボタン)にする
//!  ・START(押せる時) : 金色。出てきた瞬間に弾んで現れ、鼓動のように脈打ち、光が流れ、輪が外へ広がる。
//!  ・START(押せない時): 暗い色。文字の下に READY の数だけ枠の色で光る目盛り(4つ)
//!  ・戻る              : 小さく控えめな暗い色。選んでいる時だけ 1P の色になる
//!  文字はどれも白っぽい色 + 濃いふち + 影にして、面の色に埋もれないようにする
//! @param back    「戻る」ボタンか(左向きの矢印を付ける)
//! @param enabled 押せるか(START は全員 READY の時だけ)
void PoittersPoint_CharacterSelect::drawBottomButton(float x, float y, float w, float h, const char* text, bool focused, bool back, bool enabled) const
{
    const Layout       l;
    const unsigned int dark  = GetColor(20, 14, 30);
    const unsigned int gold  = GetColor(255, 240, 120);
    const bool         start = !back;
    const bool         hot   = start && enabled;    // 押すべき START

    // ---- 大きさの演出(真ん中を中心に拡大縮小) ----
    float scale = 1.0f;
    if(hot) {
        const float k = all_ready_time_ / 0.45f;
        if(k < 1.0f) {
            scale = 1.0f + 0.35f * sinf(k * DX_PI_F * 2.5f) * (1.0f - k);    // 弾んで現れる
        }
        else if(focused) {
            // 鼓動(ドクン、ドクン)
            const float beat = fmodf(time_, 1.0f);
            scale            = 1.0f + 0.06f * std::max(sinf(beat * DX_PI_F * 4.0f), 0.0f) * (beat < 0.5f ? 1.0f : 0.0f);
        }
    }
    const float cx = x + w * 0.5f;
    const float cy = y + h * 0.5f;
    w *= scale;
    h *= scale;
    x = cx - w * 0.5f;
    y = cy - h * 0.5f;

    // ---- 形: 斜めの平行四辺形(左下・右上が出る。帯と同じ向き) ----
    const float slant = h * 0.32f;
    const float depth = l.S(back ? 5.0f : 7.0f);    // 下の厚み
    auto        para  = [&](float px, float py, float pw, float ph, unsigned int color) {
        DrawQuadrangleAA(px + slant, py, px + pw, py, px + pw - slant, py + ph, px, py + ph, color, TRUE);
    };
    // 上の面を、横の範囲 [u0, u1](0 〜 w - slant)だけ同じ斜めで切り出して塗る(光の筋・目盛り用)
    auto para_part = [&](float u0, float u1, float v0, float v1, unsigned int color) {
        u0 = std::clamp(u0, 0.0f, w - slant);
        u1 = std::clamp(u1, 0.0f, w - slant);
        if(u1 <= u0)
            return;
        // 高さ v の所の左端は x + slant * (1 - v / h)
        auto lx = [&](float v) { return x + slant * (1.0f - v / h); };
        DrawQuadrangleAA(lx(v0) + u0, y + v0, lx(v0) + u1, y + v0, lx(v1) + u1, y + v1, lx(v1) + u0, y + v1, color, TRUE);
    };

    // 色(文字はどのボタンも白っぽい色 + 濃いふち + 影にして、面の色に埋もれないようにする)
    unsigned int face_top, face_bot, side, edge_color, text_color;
    if(hot) {
        // 金色 → オレンジ。白い文字が浮くように、明るすぎない色にする
        face_top   = focused ? GetColor(255, 205, 70) : GetColor(196, 160, 72);
        face_bot   = focused ? GetColor(235, 110, 20) : GetColor(150, 96, 40);
        side       = focused ? GetColor(140, 50, 10) : GetColor(90, 50, 20);
        edge_color = dark;
        text_color = focused ? GetColor(255, 255, 255) : GetColor(235, 228, 210);
    }
    else if(start) {
        face_top   = GetColor(62, 60, 82);
        face_bot   = GetColor(38, 36, 52);
        side       = GetColor(18, 16, 26);
        edge_color = dark;
        text_color = GetColor(225, 222, 238);
    }
    else {
        // 戻る: 選んでいる時は 1P の色(枠のカーソルと同じ色)
        const unsigned int p1 = HUD::GetSlotColor(0);
        face_top              = focused ? LerpColor(p1, GetColor(255, 255, 255), 0.2f) : GetColor(66, 62, 84);
        face_bot              = focused ? LerpColor(p1, GetColor(0, 0, 0), 0.35f) : GetColor(42, 38, 56);
        side                  = focused ? LerpColor(p1, GetColor(0, 0, 0), 0.65f) : GetColor(20, 18, 28);
        edge_color            = dark;
        text_color            = focused ? GetColor(255, 255, 255) : GetColor(215, 212, 230);
    }
    // 文字: 少し右下に濃い影 → 濃いふち付きの文字
    // 文字がボタンの面(斜めの形なので、どの高さでも横幅は w - slant)からはみ出さないように、
    // 入りきらない時は縮める。まだ押せない START は下に目盛りがあるので、少し小さめにする
    const float text_w_raw = static_cast<float>(GetDrawStringWidthToHandle(text, static_cast<int>(strlen(text)), font_button_));
    const float arrow_w    = back ? l.S(13.0f + 8.0f) : 0.0f;    // 戻るの矢印 + 間
    const float avail_w    = (w - slant) - l.S(32.0f) - arrow_w;  // 左右に 16 ずつ余白
    const float max_scale  = (start && !enabled) ? 0.8f : 1.0f;
    const float text_scale = (text_w_raw > 0.0f) ? std::min(max_scale, avail_w / text_w_raw) : 1.0f;
    const float text_w     = text_w_raw * text_scale;
    const float text_h     = static_cast<float>(GetFontSizeToHandle(font_button_)) * text_scale;
    auto        draw_text  = [&](float tx, float ty, bool center) {
        const float sh = l.S(2.5f);
        const float x0 = center ? tx - text_w * 0.5f : tx;
        const float y0 = ty - text_h * 0.5f;
        DrawExtendStringFToHandle(x0 + sh, y0 + sh, text_scale, text_scale, text, dark, font_button_, dark);
        DrawExtendStringFToHandle(x0, y0, text_scale, text_scale, text, text_color, font_button_, dark);
    };

    // ---- 押すべき START の後ろ: 外へ広がる輪と光 ----
    if(hot && focused) {
        for(int k = 1; k <= 3; ++k) {
            const float g = l.S(5.0f * k);
            SetAdd(0.10f);
            para(x - g, y - g, w + g * 2.0f, h + g * 2.0f + depth, GetColor(255, 200, 60));
        }
        ResetBlend();
        // 1.2 秒ごとに、ボタンの形の輪が外へ広がって消える
        const float ring = fmodf(time_, 1.2f) / 0.8f;
        if(ring < 1.0f) {
            const float g = l.S(4.0f + 26.0f * EaseOut(ring));
            const float a = 1.0f - ring;
            const float t = l.S(3.0f) * a + 1.0f;
            SetAdd(0.8f * a);
            const float x0 = x - g, y0 = y - g, x1 = x + w + g, y1 = y + h + g + depth;
            DrawLineAA(x0 + slant, y0, x1, y0, gold, t);
            DrawLineAA(x1, y0, x1 - slant, y1, gold, t);
            DrawLineAA(x1 - slant, y1, x0, y1, gold, t);
            DrawLineAA(x0, y1, x0 + slant, y0, gold, t);
            ResetBlend();
        }
    }

    // ---- 本体: 濃いふち → 下の厚み → 上の面(縦のグラデーション) ----
    const float e = l.S(3.0f);
    para(x - e, y - e, w + e * 2.0f, h + depth + e * 2.0f, edge_color);
    para(x, y + depth, w, h, side);
    {
        constexpr int STEPS = 12;
        for(int i = 0; i < STEPS; ++i) {
            const float v0 = h * i / STEPS;
            const float v1 = h * (i + 1) / STEPS + 0.5f;
            para_part(0.0f, w - slant, v0, std::min(v1, h), LerpColor(face_top, face_bot, static_cast<float>(i) / (STEPS - 1)));
        }
    }
    // 上のふちのつや
    SetAdd(hot ? 0.5f : 0.15f);
    para_part(l.S(4.0f), w - slant - l.S(4.0f), l.S(2.0f), l.S(5.0f), GetColor(255, 255, 255));
    ResetBlend();

    // 押すべき START の上を、斜めの光が流れる
    if(hot) {
        const float cycle = fmodf(time_, 1.6f) / 0.7f;
        if(cycle < 1.0f) {
            const float band = w * 0.18f;
            const float u    = -band + (w - slant + band * 2.0f) * cycle;
            SetAdd(focused ? 0.35f : 0.15f);
            para_part(u, u + band, 0.0f, h, GetColor(255, 255, 255));
            ResetBlend();
        }
    }

    // ---- 中身 ----
    // 斜めの形の見た目の真ん中(上下の真ん中の高さで、左右の真ん中)
    const float mid_x = x + w * 0.5f;
    const float mid_y = y + h * 0.5f;
    if(back) {
        // 左向きの矢印 + 文字。選んでいる時は矢印が左へ小さく揺れる
        const float aw   = l.S(13.0f);
        const float gap  = l.S(8.0f);
        const float left = mid_x - (aw + gap + text_w) * 0.5f;
        const float sway = focused ? -fabsf(sinf(time_ * 5.0f)) * l.S(3.0f) : 0.0f;
        const float ax   = left + sway;
        const float o    = l.S(2.5f);
        DrawTriangleAA(ax - o, mid_y, ax + aw + o, mid_y - aw * 0.7f - o, ax + aw + o, mid_y + aw * 0.7f + o, dark, TRUE);
        DrawTriangleAA(ax, mid_y, ax + aw, mid_y - aw * 0.7f, ax + aw, mid_y + aw * 0.7f, text_color, TRUE);
        draw_text(left + aw + gap, mid_y, false);
    }
    else if(hot) {
        draw_text(mid_x, mid_y, true);
    }
    else {
        // まだ押せない: 「READY 2/4」と、その下に READY の数だけ光る目盛り
        draw_text(mid_x, mid_y - h * 0.12f, true);
        const float seg_w = (w - slant) * 0.16f;
        const float seg_g = l.S(5.0f);
        const float total = seg_w * SLOT_COUNT + seg_g * (SLOT_COUNT - 1);
        const float u0    = (w - slant - total) * 0.5f;
        const float v0    = h * 0.74f;
        const float v1    = h * 0.86f;
        for(int i = 0; i < SLOT_COUNT; ++i) {
            const bool  on  = slots_[i].ready_;
            const float pop = on ? std::max(1.0f - slots_[i].ready_time_ / 0.25f, 0.0f) : 0.0f;    // 決めた瞬間だけ白く光る
            const float u   = u0 + (seg_w + seg_g) * i;
            para_part(u, u + seg_w, v0, v1, on ? LerpColor(HUD::GetSlotColor(i), GetColor(255, 255, 255), pop) : GetColor(84, 80, 104));
        }
    }

    // 選んでいるボタンの上に、弾む三角のカーソル(枠のカーソルと同じ形)
    if(focused) {
        const float bounce = fabsf(sinf(time_ * 5.0f)) * l.S(5.0f);
        const float ty     = y - e - l.S(6.0f) - bounce;
        const float hw     = l.S(10.0f);
        DrawTriangleAA(mid_x - hw - 2.0f, ty - l.S(12.0f) - 2.0f, mid_x + hw + 2.0f, ty - l.S(12.0f) - 2.0f, mid_x, ty + 2.0f, dark, TRUE);
        DrawTriangleAA(mid_x - hw, ty - l.S(12.0f), mid_x + hw, ty - l.S(12.0f), mid_x, ty, HUD::GetSlotColor(0), TRUE);
    }
}

void PoittersPoint_CharacterSelect::openBackPopup()
{
    back_popup_.Open(u8"タイトルに戻りますか？", u8"キャラクターの選択はやり直しになります", GetTheme(slots_[0].chara_).accent_);
}

//! 枠の上の操作案内。矢印キーと Space の画像(試合中の HUD と同じ形)で、今できる操作だけを出す
//! キーを押している間は、そのキーの画像が押した形になる(WASD で押しても同じ)
void PoittersPoint_CharacterSelect::drawGuide()
{
    const Layout l;
    const bool   selecting = (state_ == SelectState::SelectCharacter);

    struct Entry
    {
        std::vector<GuideKey> keys;
        const char*           text;
    };
    std::vector<Entry> entries;
    if(selecting && !slots_[focus_slot_].ready_) {
        entries = {
            {{GuideKey::Left, GuideKey::Right},         u8"枠を選ぶ"},
            {   {GuideKey::Up, GuideKey::Down}, u8"キャラクター変更"},
            {                {GuideKey::Space},             u8"決定"},
        };
    }
    else if(selecting) {
        // READY の枠を選んでいる時は、キャラクターを変えられない(取り消しは右上の BackSpace)
        entries = {
            {{GuideKey::Left, GuideKey::Right}, u8"枠を選ぶ"},
        };
    }
    else if(state_ == SelectState::FocusBackButton) {
        // キャラクター選択の途中で「戻る」を選んでいる
        entries = {
            {{GuideKey::Left, GuideKey::Right},       u8"枠に戻る"},
            {{GuideKey::Space}, u8"タイトルに戻る"},
        };
    }
    else {
        entries = {
            {{GuideKey::Left, GuideKey::Right},                                                            u8"ボタンを選ぶ"},
            {                {GuideKey::Space}, focus_button_ == BottomButton::Decide ? u8"ゲーム開始" : u8"タイトルに戻る"},
            {                   {GuideKey::Up},                                                                u8"取り消し"},
        };
    }

    // 帯の高さ 48。画面の上端から離し、左右の端は枠の並びにそろえる(右上の BackSpace の案内も同じ高さ・大きさ)
    // 選んでいる枠の上の ▼ カーソル(枠の上端から 28 まで)とも重ならない
    const float key_h = l.S(32.0f);
    const float cy    = l.Y(GUIDE_CY);
    const float pad   = l.S(26.0f);    // 斜めの帯なので、左右は広めに空ける

    auto key_width = [&](GuideKey key) {
        const int image = guide_keys_[static_cast<int>(key)].up_;
        int       w = 0, h = 0;
        if(image != -1)
            GetGraphSize(image, &w, &h);
        return h > 0 ? key_h * static_cast<float>(w) / static_cast<float>(h) : 0.0f;
    };
    auto text_width = [&](const char* text) { return static_cast<float>(GetDrawStringWidthToHandle(text, static_cast<int>(strlen(text)), font_guide_)); };

    // 全体の幅を測って、後ろに半透明の帯を敷く
    float total = 0.0f;
    for(size_t i = 0; i < entries.size(); ++i) {
        for(GuideKey key : entries[i].keys) total += key_width(key) + l.S(3.0f);
        total += l.S(6.0f) + text_width(entries[i].text);
        if(i + 1 < entries.size())
            total += l.S(26.0f);
    }
    // 帯: 「ALL READY!」の帯と同じ向きの斜めの形。濃い色に、上下に金色の細い線
    const float x0    = l.X(CARDS_LEFT);
    const float x1    = x0 + total + pad * 2.0f;
    const float top   = cy - l.S(24.0f);
    const float bot   = cy + l.S(24.0f);
    const float slant = l.S(14.0f);
    SetAlpha(0.82f);
    DrawQuadrangleAA(x0 + slant, top, x1 + slant, top, x1 - slant, bot, x0 - slant, bot, GetColor(20, 14, 30), TRUE);
    ResetBlend();
    SetAlpha(0.9f);
    DrawLineAA(x0 + slant, top, x1 + slant, top, GetColor(255, 240, 120), l.S(2.0f));
    DrawLineAA(x0 - slant, bot, x1 - slant, bot, GetColor(255, 240, 120), l.S(2.0f));
    ResetBlend();

    // キー → 説明の順に並べる。項目の間には金色の小さなひし形
    float x = x0 + pad;
    for(size_t i = 0; i < entries.size(); ++i) {
        for(GuideKey key : entries[i].keys) {
            const KeyImage& img   = guide_keys_[static_cast<int>(key)];
            const bool      held  = isGuideKeyHeld(key);
            const int       image = (held && img.down_ != -1) ? img.down_ : img.up_;
            const float     w     = key_width(key);
            if(image != -1)
                DrawExtendGraphF(x, cy - key_h * 0.5f, x + w, cy + key_h * 0.5f, image, TRUE);
            x += w + l.S(3.0f);
        }
        x += l.S(6.0f);
        DrawStringLeft(x, cy, entries[i].text, GetColor(255, 255, 255), font_guide_, GetColor(20, 14, 30));
        x += text_width(entries[i].text);
        if(i + 1 < entries.size()) {
            const float dx = x + l.S(13.0f);
            const float d  = l.S(4.0f);
            SetAlpha(0.8f);
            DrawQuadrangleAA(dx, cy - d, dx + d, cy, dx, cy + d, dx - d, cy, GetColor(255, 240, 120), TRUE);
            ResetBlend();
            x += l.S(26.0f);
        }
    }
}

bool PoittersPoint_CharacterSelect::isGuideKeyHeld(GuideKey key) const
{
    switch(key) {
    case GuideKey::Up:
        return Input::IsKey(KEY_INPUT_W) || Input::IsKey(KEY_INPUT_UP);
    case GuideKey::Left:
        return Input::IsKey(KEY_INPUT_A) || Input::IsKey(KEY_INPUT_LEFT);
    case GuideKey::Down:
        return Input::IsKey(KEY_INPUT_S) || Input::IsKey(KEY_INPUT_DOWN);
    case GuideKey::Right:
        return Input::IsKey(KEY_INPUT_D) || Input::IsKey(KEY_INPUT_RIGHT);
    case GuideKey::Space:
        return Input::IsKey(KEY_INPUT_SPACE) || Input::IsKey(KEY_INPUT_RETURN);
    default:
        return false;
    }
}

void PoittersPoint_CharacterSelect::Exit()
{
    back_popup_.Exit();
    DeleteFont(font_button_);
    DeleteFont(font_guide_);
    for(auto& key : guide_keys_) {
        for(int* handle : {&key.up_, &key.down_}) {
            if(*handle != -1) {
                DeleteGraph(*handle);
                *handle = -1;
            }
        }
    }
    DeleteFont(font_slot_);
    DeleteFont(font_name_);
    DeleteFont(font_tag_);
    DeleteFont(font_info_);
    DeleteFont(font_special_);
    DeleteFont(font_stamp_);
    DeleteFont(font_banner_);
    DeleteFont(font_random_);
    DeleteFont(font_random_s_);
}

void PoittersPoint_CharacterSelect::GUI()
{
}

}    // namespace PoittersPoint
