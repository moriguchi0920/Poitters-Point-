// TsubuNova のエフェクトを DxLib(D3D11)で再生するための部品(ヘッダーだけ)
//
// 上流のランタイム(repo/unreal/TsubuNova/Source/TsubuNova/Public の TsubuNovaCore.h / TsubuNovaSpatial.h /
// TsubuNovaBake.h)を改変せずに使い、UE の ATsubuNovaEffectActor::Tick と同じ順で四角を作る。
//
//   TsubuNovaDx::VolumeCache … 焼き込んだ体積(Volume<i>.bytes、FLX2)を読み、時刻ごとに N×N² のテクスチャへ展開する
//   TsubuNovaDx::Builder     … 1 つのエフェクトの今の時刻の四角を、描く順に作る(体積のスライスを含め奥→手前に並べる)
//   TsubuNovaDx::SceneGrab   … エフェクトを描く前の画面を写す(horizon の層の周りの歪み。Unity の GrabPass)
//   TsubuNovaDx::DrawQuads   … VERTEX3DSHADER の四角を PMA で描く(体積のテクスチャか画面の写しを t0 に付ける)
//
// 使い方(ざっと):
//   VolumeCache vol; if(clip.Baked) vol.Load("Volume3.bytes");     // エフェクトの番号 = Library[] の番号
//   Builder b;  b.Reset(clip);                                         // clip = TsubuNova::Library[i]
//   毎フレーム: bool cached = vol.Update(time);
//               b.Build(clip, time, view, place, cached ? &vol : nullptr, step, lod, [&](const TsubuNova::Vertex& v){...});
//               if(UsesSceneGrab(clip)) grab.Capture();                  // 不透明なものを描いた後、エフェクトより前に 1 回
//               DrawQuads(vtx, vs, ps, cached ? vol.Graph() : -1, grab.Graph());
// PS は tn_ps.hlsl(TsubuNovaTexture を register(t0) に持つ)を使う。
//
// テクスチャは t0 の 1 つだけを使う。DxLib 3.24 の DrawPolygonIndexed3DToShader では SetUseTextureToShader の
// ステージ 1 以上がシェーダーに届かず(GetDimensions が 0)、0 を空けて 1 だけ付けると落ちるため。
// 1 枚の四角が使うのは体積(style >= 62 のスライス)か画面の写し(style 8〜9 の horizon の面)のどちらかなので、
// DrawQuads は並んだ四角を続きごとに分け、その続きが使う方を t0 に付けて順に描く(描く順は変わらない)。
#pragma once
#include <DxLib.h>
#include <d3d11.h>
#include <algorithm>
#include <cstring>
#include <memory>
#include <vector>
#include "TsubuNovaCore.h"
#include "TsubuNovaSpatial.h"
#include "TsubuNovaBake.h"

namespace TsubuNovaDx {

//! PS がテクスチャを読むスロット(tn_ps.hlsl の register(t0) と合わせる)。体積と画面の写しで共用する
constexpr int kTextureSlot = 0;

//! 画面を写す必要があるエフェクトか(horizon の層を持つ。Godot の書き出しが TSUBUNOVA_REFRACTION を付ける条件と同じ)
template <class Clip>
bool UsesSceneGrab(const Clip& clip)
{
    for(int i = 0; i < clip.LayerCount; ++i)
        if(clip.Layers[i].Path == TsubuNova::Motion::Horizon)
            return true;
    return false;
}

//---------------------------------------------------------------------------
//! 画面の写し(Unity の GrabPass "_TsubuNovaScene"、Godot の hint_screen_texture と同じ役目)
//! 不透明なもの(地面・キャラ)を描いた後、エフェクトを描く前に写す。1 フレームに 1 回でよい
//!   Capture()              … DxLib の描画先(SetDrawScreen で選んだもの)を写す。DxLib だけで描いているならこれ
//!   CaptureCurrentTarget() … 今 D3D11 に付いている描画先を写す。自前で OMSetRenderTargets している
//!                            プロジェクト(BaseProject の HDR の描画先など)はこれ
//!   CaptureTexture(tex)    … 指定した ID3D11Texture2D を写す
//---------------------------------------------------------------------------
class SceneGrab
{
public:
    SceneGrab()                            = default;
    SceneGrab(const SceneGrab&)            = delete;
    SceneGrab& operator=(const SceneGrab&) = delete;
    ~SceneGrab() { Release(); }

    bool Capture()
    {
        int w = 0, h = 0;
        DxLib::GetDrawScreenSize(&w, &h);
        if(w <= 0 || h <= 0)
            return false;
        if(graph_ < 0 || tex_ || w != w_ || h != h_) {
            Release();
            graph_ = DxLib::MakeScreen(w, h, FALSE);
            w_     = w;
            h_     = h;
            if(graph_ < 0)
                return false;
        }
        return DxLib::GetDrawScreenGraph(0, 0, w, h, graph_) == 0;
    }

    bool CaptureCurrentTarget()
    {
        DxLib::RenderVertex();    // DxLib に溜まった描画を先に流す
        auto* ctx = static_cast<ID3D11DeviceContext*>(const_cast<void*>(DxLib::GetUseDirect3D11DeviceContext()));
        if(!ctx)
            return false;
        ID3D11RenderTargetView* rtv = nullptr;
        ctx->OMGetRenderTargets(1, &rtv, nullptr);
        if(!rtv)
            return false;
        D3D11_RENDER_TARGET_VIEW_DESC rd{};
        rtv->GetDesc(&rd);
        ID3D11Resource* res = nullptr;
        rtv->GetResource(&res);
        rtv->Release();
        ID3D11Texture2D* src = nullptr;
        if(res) {
            res->QueryInterface(__uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&src));
            res->Release();
        }
        if(!src)
            return false;
        const bool ok = CaptureTexture(src, rd.Format);
        src->Release();
        return ok;
    }

    //! @param format 写しの形式(DXGI_FORMAT_UNKNOWN なら src と同じ。src が TYPELESS の時は描画先の形式を渡す)
    bool CaptureTexture(ID3D11Texture2D* src, DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN)
    {
        if(!src)
            return false;
        DxLib::RenderVertex();
        auto* dev = static_cast<ID3D11Device*>(const_cast<void*>(DxLib::GetUseDirect3D11Device()));
        auto* ctx = static_cast<ID3D11DeviceContext*>(const_cast<void*>(DxLib::GetUseDirect3D11DeviceContext()));
        if(!dev || !ctx)
            return false;
        D3D11_TEXTURE2D_DESC sd{};
        src->GetDesc(&sd);
        if(format == DXGI_FORMAT_UNKNOWN)
            format = sd.Format;
        if(!tex_ || (int)sd.Width != w_ || (int)sd.Height != h_ || format != format_) {
            Release();
            D3D11_TEXTURE2D_DESC d{};
            d.Width            = sd.Width;
            d.Height           = sd.Height;
            d.MipLevels        = 1;
            d.ArraySize        = 1;
            d.Format           = format;
            d.SampleDesc.Count = 1;
            d.Usage            = D3D11_USAGE_DEFAULT;
            d.BindFlags        = D3D11_BIND_SHADER_RESOURCE;
            if(FAILED(dev->CreateTexture2D(&d, nullptr, &tex_))) {
                tex_ = nullptr;
                return false;
            }
            graph_ = DxLib::CreateGraphFromID3D11Texture2D(tex_);
            if(graph_ < 0) {
                Release();
                return false;
            }
            w_      = (int)sd.Width;
            h_      = (int)sd.Height;
            format_ = format;
        }
        if(sd.SampleDesc.Count > 1)
            ctx->ResolveSubresource(tex_, 0, src, 0, format);
        else
            ctx->CopySubresourceRegion(tex_, 0, 0, 0, 0, src, 0, nullptr);
        return true;
    }

    void Release()
    {
        if(graph_ >= 0)
            DxLib::DeleteGraph(graph_);
        if(tex_)
            tex_->Release();
        graph_ = -1;
        tex_   = nullptr;
        w_ = h_ = 0;
        format_ = DXGI_FORMAT_UNKNOWN;
    }

    //! 写した画面(DxLib のグラフィックハンドル。まだ無ければ -1)
    int Graph() const { return graph_; }

private:
    int              graph_ = -1, w_ = 0, h_ = 0;
    ID3D11Texture2D* tex_    = nullptr;    //!< CaptureTexture で作った写し(Capture では使わない)
    DXGI_FORMAT      format_ = DXGI_FORMAT_UNKNOWN;
};

//---------------------------------------------------------------------------
//! 焼き込んだ体積
//---------------------------------------------------------------------------
class VolumeCache
{
public:
    VolumeCache()                              = default;
    VolumeCache(const VolumeCache&)            = delete;
    VolumeCache& operator=(const VolumeCache&) = delete;
    ~VolumeCache() { Release(); }

    //! 中身のバイト列(同じ Volume<i>.bytes を出す時は ReadFile で 1 回読み、Open に渡して共有する)
    using Bytes = std::shared_ptr<const std::vector<unsigned char>>;

    //! ファイルを読む(DxLib の FileRead を使うので、DXA の中のファイルも読める)。読めなければ nullptr
    static Bytes ReadFile(const TCHAR* path)
    {
        const LONGLONG size = DxLib::FileRead_size(path);
        if(size <= 0 || size > 0x7fffffff)
            return nullptr;
        const int fh = DxLib::FileRead_open(path);
        if(fh == 0 || fh == -1)
            return nullptr;
        auto      bytes = std::make_shared<std::vector<unsigned char>>((size_t)size);
        const int read  = DxLib::FileRead_read(bytes->data(), (int)size, fh);
        DxLib::FileRead_close(fh);
        return read == (int)size ? bytes : nullptr;
    }
#ifdef UNICODE
    //! UNICODE のプロジェクト(BaseProject など)で char の名前を渡す時
    static Bytes ReadFile(const char* path)
    {
        wchar_t w[MAX_PATH] = {};
        if(!MultiByteToWideChar(CP_ACP, 0, path, -1, w, MAX_PATH))
            return nullptr;
        return ReadFile(w);
    }
#endif

    //! 読んだバイト列を使う(中身はコピーせず共有する)。形式が違えば false
    bool Open(Bytes bytes)
    {
        Release();
        if(!bytes || bytes->size() > 0x7fffffff)
            return false;
        data_ = std::move(bytes);
        if(!bake_.Open(data_->data(), (int)data_->size())) {
            Release();
            return false;
        }
        a_.resize(bake_.Bytes);
        b_.resize(bake_.Bytes);
        soft_ = DxLib::MakeARGB8ColorSoftImage(bake_.N, bake_.N * bake_.N);
        if(soft_ < 0) {
            Release();
            return false;
        }
        return true;
    }

    //! ファイルから読む。読めなければ false(その時は生の粒で描く)
    template <class Char>
    bool Load(const Char* path)
    {
        return Open(ReadFile(path));
    }

    //! メモリから読む(中でコピーする)
    bool LoadFromMemory(const void* data, size_t size)
    {
        if(!data) {
            Release();
            return false;
        }
        const auto* p = static_cast<const unsigned char*>(data);
        return Open(std::make_shared<std::vector<unsigned char>>(p, p + size));
    }

    void Release()
    {
        if(graph_ >= 0)
            DxLib::DeleteGraph(graph_);
        if(soft_ >= 0)
            DxLib::DeleteSoftImage(soft_);
        graph_ = soft_ = -1;
        data_.reset();
        a_.clear();
        b_.clear();
        bake_  = TsubuNova::Bake{};
        ready_ = false;
    }

    //! 読めているか
    bool Loaded() const { return soft_ >= 0; }

    //! 時刻 time(秒、エフェクトの始まりから)の体積をテクスチャへ送る
    //! @return true = 焼き込みで描く(Builder に渡す)。false = 使えない(生の粒で描く)
    bool Update(float time)
    {
        ready_ = false;
        if(!Loaded())
            return false;
        if(!bake_.Sample(time, a_.data(), b_.data()))
            return false;
        ready_ = true;
        if(bake_.Span <= 0.f)
            return true;    // 今は空(スライスは出さない)
        // RGBA → ARGB8 のソフトイメージ(メモリ上は B,G,R,A)。行の並びはそのまま(v=0 が 1 行目)
        auto*     dst   = static_cast<unsigned char*>(DxLib::GetImageAddressSoftImage(soft_));
        const int pitch = DxLib::GetPitchSoftImage(soft_);
        const int n = bake_.N, w = n, h = n * n;
        for(int y = 0; y < h; ++y) {
            const unsigned char* s = a_.data() + (size_t)y * w * 4;
            unsigned char*       d = dst + (size_t)y * pitch;
            for(int x = 0; x < w; ++x, s += 4, d += 4) {
                d[0] = s[2];
                d[1] = s[1];
                d[2] = s[0];
                d[3] = s[3];
            }
        }
        if(graph_ < 0)
            graph_ = DxLib::CreateGraphFromSoftImage(soft_);
        else
            DxLib::ReCreateGraphFromSoftImage(soft_, graph_);
        if(graph_ < 0) {
            ready_ = false;
            return false;
        }
        return true;
    }

    //! 最後の Update が成功したか
    bool Ready() const { return ready_; }
    //! 体積のテクスチャ(DxLib のグラフィックハンドル。まだ無ければ -1)
    int Graph() const { return graph_; }
    //! 上流の読み手(N・Span・Center・Slices)
    const TsubuNova::Bake& Bake() const { return bake_; }

private:
    Bytes                      data_;     // bake_ が指している(共有)
    std::vector<unsigned char> a_, b_;    // 展開した 2 フレーム
    TsubuNova::Bake            bake_;
    int                        soft_  = -1;
    int                        graph_ = -1;
    bool                       ready_ = false;
};

//---------------------------------------------------------------------------
//! 1 つのエフェクトの四角を作る(岩・煙・破片の層の状態を持つ)
//! Clip は生成した TsubuNovaLibrary.h にある TsubuNova::Clip(このヘッダーより後に include してもよいよう、型は引数で受ける)
//---------------------------------------------------------------------------
class Builder
{
public:
    //! エフェクトを変えた時・最初から出し直す時に呼ぶ
    template <class Clip>
    void Reset(const Clip& clip)
    {
        spatial_.clear();
        spatial_.resize(clip.LayerCount);
    }

    //! 種を変えて出し直す(同じエフェクトを何回も出す時、毎回違う形にする。0 = エフェクトの種のまま)
    //! 体積の焼き込みは 1 つの種で作ってあるので、焼き込みのスライスの形は変わらない
    template <class Clip>
    void Reset(const Clip& clip, unsigned seed)
    {
        seed_ = seed;
        Reset(clip);
    }

    //! 今の時刻の四角を、描く順に emit(const TsubuNova::Vertex&) へ 1 頂点ずつ渡す(4 つで 1 枚)
    //! @param view   カメラの右・上(エフェクトのローカル、TsubuNova の座標)
    //! @param place  置き方(UE の Placement。大きさ・狙う所)
    //! @param volume 焼き込みで描くなら Update が true を返したもの。nullptr なら生の粒(煙の層を CPU で作る)
    //! @param volumeStep 1 = スライス 2N 枚、2 = N 枚(遠い時。UE の VolumeLodDistance)
    //! @param lod    粒を減らす割合(Clip::DistanceLod)
    //! 頂点の Position は place.Point を通したもの(エフェクトのローカル、cm、Z 上)
    template <class Clip, class Emit>
    void Build(const Clip&                 clip,
               float                       time,
               TsubuNova::View             view,
               const TsubuNova::Placement& place,
               const VolumeCache*          volume,
               int                         volumeStep,
               float                       lod,
               Emit&&                      emit)
    {
        using namespace TsubuNova;
        if((int)spatial_.size() != clip.LayerCount)
            Reset(clip);
        const bool cached = volume && volume->Ready();
        const Vec  eye    = Spatial::Cross3(view.Up, view.Right);
        auto       out    = [&](const Vertex& v) {
            Vertex o   = v;
            o.Position = place.Point(v.Position);
            emit(o);
        };
        auto quad = [&](Vertex a, Vertex b, Vertex c, Vertex d) {
            out(a);
            out(b);
            out(c);
            out(d);
        };
        auto collect = [&](Vertex a, Vertex b, Vertex c, Vertex d) {
            sorted_.push_back({
                {a, b, c, d},
                (a.Position + b.Position + c.Position + d.Position).Dot(eye)
            });
        };
        auto flush = [&]() {
            if(sorted_.empty())
                return;
            std::stable_sort(sorted_.begin(), sorted_.end(), [](const Q& x, const Q& y) { return x.depth < y.depth; });
            for(auto& q : sorted_) quad(q.v[0], q.v[1], q.v[2], q.v[3]);
            sorted_.clear();
        };
        sorted_.clear();
        if(cached && volume->Bake().Span > 0.f)
            volume->Bake().Slices(view, time, clip.Turbulence, volumeStep < 2 ? 1 : 2, collect);
        for(int i = 0; i < clip.LayerCount; ++i) {
            const Layer    l    = place.Bind(clip.Layers[i], i);
            const unsigned seed = (seed_ ? seed_ : unsigned(clip.Seed)) + unsigned(i) * 1000003u;
            if(l.Path == Motion::Rock || l.Path == Motion::Volume || l.Path == Motion::Debris) {
                // 焼き込みで描く時は、煙の層(火の粉の形を除く)はスライスが代わりになる
                if(cached && l.Path == Motion::Volume && l.Sprite != Shape::Spark)
                    continue;
                if(!spatial_[i])
                    spatial_[i] = std::make_unique<Spatial>();
                spatial_[i]->Render(l, seed, time, view.Right, view.Up, [&](Vertex a, Vertex b, Vertex c, Vertex d) {
                    if(!cached || (a.Style < 61.f && a.Energy > 0.f))
                        collect(a, b, c, d);
                });
            }
            else if(cached)
                Sample(l, seed, time, view, collect, lod);    // スライスと前後が交わるので、まとめて並べる
            else {
                flush();
                Sample(l, seed, time, view, quad, lod);
            }
        }
        flush();
    }

private:
    struct Q
    {
        TsubuNova::Vertex v[4];
        float             depth;
    };
    std::vector<std::unique_ptr<TsubuNova::Spatial>> spatial_;
    std::vector<Q>                                   sorted_;
    unsigned                                         seed_ = 0;
};

//---------------------------------------------------------------------------
//! 頂点を DxLib の形に詰める(tn_shader.hlsl / tn_ps.hlsl の前提)
//!   pos = 位置、norm = 色 rgb、spos = (energy, style, slope, 0)、u,v = uv
//---------------------------------------------------------------------------
inline VERTEX3DSHADER MakeVertex(const TsubuNova::Vertex& v, VECTOR pos, float slope)
{
    VERTEX3DSHADER o{};
    o.pos  = pos;
    o.norm = DxLib::VGet(v.Color.X, v.Color.Y, v.Color.Z);
    o.spos = DxLib::F4Get(v.Energy, v.Style, slope, 0.f);
    o.u    = v.U;
    o.v    = v.V;
    o.dif  = DxLib::GetColorU8(255, 255, 255, 255);
    o.spc  = DxLib::GetColorU8(0, 0, 0, 0);
    return o;
}

//---------------------------------------------------------------------------
//! 四角を描く(PMA、Z は見るが書かない、両面)。16bit の添字なので 16000 枚ずつ
//! @param volumeGraph 体積のテクスチャ(VolumeCache::Graph()。使わないなら -1)
//! @param sceneGraph  画面の写し(SceneGrab::Graph()。描画先と同じ大きさ。-1 なら歪みは出さない)
//---------------------------------------------------------------------------
inline void DrawQuads(const std::vector<VERTEX3DSHADER>& vtx, int vs, int ps, int volumeGraph, int sceneGraph = -1)
{
    static std::vector<unsigned short> idx;
    const size_t                       quads = vtx.size() / 4;
    if(quads == 0)
        return;
    if(idx.size() < 16000 * 6) {
        idx.resize(16000 * 6);
        for(size_t q = 0; q < 16000; ++q)
            for(int k = 0; k < 6; ++k) idx[q * 6 + k] = (unsigned short)(q * 4 + "\0\1\2\0\2\3"[k]);
    }
    DxLib::SetUseVertexShader(vs);
    DxLib::SetUsePixelShader(ps);
    DxLib::SetDrawBlendMode(DX_BLENDMODE_PMA_ALPHA, 255);
    DxLib::SetUseZBuffer3D(TRUE);
    DxLib::SetWriteZBuffer3D(FALSE);
    DxLib::SetUseBackCulling(FALSE);
    // 四角が t0 に要るもの: 0 = 何でもよい、1 = 体積、2 = 画面の写し
    auto need = [&](size_t q) {
        const float style = vtx[q * 4].spos.y;
        return style >= 62.f ? 1 : (style >= 8.f && style < 9.f) ? 2 : 0;
    };
    size_t s = 0;
    while(s < quads) {
        int    kind = 0;
        size_t e    = s;
        for(; e < quads && e - s < 16000; ++e) {
            const int k = need(e);
            if(k == 0)
                continue;
            if(kind == 0)
                kind = k;
            else if(k != kind)
                break;
        }
        DxLib::SetUseTextureToShader(kTextureSlot, kind == 1 ? volumeGraph : kind == 2 ? sceneGraph : -1);
        DxLib::DrawPolygonIndexed3DToShader(&vtx[s * 4], (int)((e - s) * 4), idx.data(), (int)((e - s) * 2));
        s = e;
    }
    DxLib::SetUseTextureToShader(kTextureSlot, -1);
    DxLib::SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 255);
    DxLib::SetUseVertexShader(-1);
    DxLib::SetUsePixelShader(-1);
}

}    // namespace TsubuNovaDx
