#pragma once
//---------------------------------------------------------------------------
//! @file   PoittersPoint_Option.h
//! @brief  オプション(ボリューム・明るさ)
//! @details Option     : 設定の値。ゲーム全体に反映し、ファイルに保存する(次に起動した時も残る)
//!          OptionMenu : 設定を変える画面。タイトルの右上のボタンから開く
//!          表示の位置・大きさは 1280x720 を基準に書き、画面サイズに合わせて拡大縮小する。
//---------------------------------------------------------------------------

namespace PoittersPoint {

//===========================================================================
//! 設定の値
//===========================================================================
class Option
{
public:
    static constexpr int VALUE_MAX          = 100;    //!< 値の最大(最小は 0)
    static constexpr int DEFAULT_VOLUME     = 100;    //!< ボリュームの初期値
    static constexpr int DEFAULT_BRIGHTNESS = 50;     //!< 明るさの初期値(50 で元の色のまま)

    //! @brief 保存した設定を読み込んで反映する (ゲームの起動時に呼ぶ)
    static void Load();

    //! @brief 設定をファイルに保存する
    static void Save();

    static int GetVolume() { return volume_; }
    static int GetBrightness() { return brightness_; }

    //! @brief ボリュームを変えて、すぐに反映する
    //! @param value 0(無音)〜100
    static void SetVolume(int value);

    //! @brief 明るさを変えて、すぐに反映する
    //! @param value 0(暗い)〜100(明るい)
    static void SetBrightness(int value);

private:
    inline static int volume_     = DEFAULT_VOLUME;
    inline static int brightness_ = DEFAULT_BRIGHTNESS;
};

//===========================================================================
//! 設定を変える画面
//===========================================================================
class OptionMenu
{
public:
    //! @brief フォントと音を読み込む (シーンの Init で呼ぶ)
    void Init();

    //! @brief フォントと音を解放する (シーンの Exit で呼ぶ。開いたままなら設定を保存する)
    void Exit();

    void Open();
    bool IsOpen() const { return is_open_; }

    //! @brief 操作 (開いている間、毎フレーム呼ぶ)
    void Update();

    //! @brief 描画 (開いている間、毎フレーム呼ぶ)
    void Draw();

private:
    //! @brief 選べる項目(上からの並び順)
    enum Item
    {
        ItemVolume,
        ItemBrightness,
        ItemReset,
        ItemClose,

        ItemCount,
    };

    //! @brief 四角形(1280x720 基準)
    struct Rect
    {
        float x_, y_, w_, h_;
    };

    void close();
    void decide(int item);

    static int  getValue(int item);
    static void setValue(int item, int value);
    static Rect getSliderRect(int item);
    static Rect getButtonRect(int item);

    //! @brief 今のボリュームが分かるように音を鳴らす
    void playSample();

    bool  is_open_  = false;
    int   select_   = ItemVolume;    //!< 選んでいる項目
    int   drag_     = -1;            //!< マウスで動かしているスライダーの項目(-1 で無し)
    float key_wait_ = 0.0f;          //!< 左右キーを押し続けた時、次に値が動くまでの時間(秒)

    int font_title_ = -1;
    int font_item_  = -1;
    int font_guide_ = -1;
    int se_sample_  = -1;
};

}    // namespace PoittersPoint
