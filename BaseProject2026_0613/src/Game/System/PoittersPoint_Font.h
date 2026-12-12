#pragma once
//---------------------------------------------------------------------------
//! @file   PoittersPoint_Font.h
//! @brief  画面表示に使うフォントの作成
//---------------------------------------------------------------------------

namespace PoittersPoint {

//! @brief 日本語を表示できるフォントを作成する
//! @details UTF-8 の文字列を受け取る設定にする(文字列は u8"..." で書く)
//!          Game.ini の UseUTF8 を変えなくても、このフォントで描く文字は文字化けしない
//! @param size  文字の大きさ(ピクセル)
//! @param thick 文字の太さ(0〜9)
//! @param edge  縁取りの太さ(ピクセル)
//! @return フォントハンドル。使い終わったら DeleteFontToHandle() で解放する
inline int CreateUtf8Font(int size, int thick, int edge)
{
    int font = CreateFontToHandle("Meiryo UI", size, thick, DX_FONTTYPE_ANTIALIASING_EDGE_8X8, -1, edge);
    if(font != -1) {
        SetFontCharCodeFormatToHandle(DX_CHARCODEFORMAT_UTF8, font);
    }
    return font;
}

}    // namespace PoittersPoint
