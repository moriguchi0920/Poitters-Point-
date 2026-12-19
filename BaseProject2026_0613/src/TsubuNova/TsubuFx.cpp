//---------------------------------------------------------------------------
//! @file   TsubuFx.cpp
//! @brief  TsubuNova(MIT)のエフェクトを再生する(BaseProject 用)
//---------------------------------------------------------------------------
#include "TsubuFx.h"
#include <System/VectorMath.h>
#include <System/Graphics/Shader.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

// TsubuNova の再生の本体(UE 用のヘッダーをそのまま使う。警告は本体の書き方なので、ここでは出さない)
#pragma warning(push)
#pragma warning(disable : 4244 4305 4456 4457 4458 4459 4100 4189 4701 4702)
#include "TsubuNovaDxLib.h"
#include "TsubuNovaLibrary.h"
#pragma warning(pop)

static_assert(sizeof(TsubuNova::kClipNames) / sizeof(TsubuNova::kClipNames[0]) == TsubuNova::ClipCount,
              "TsubuNovaNames.h と TsubuNovaLibrary.h が食い違っている(make_kit.cmd で作り直してコピーし直す)");

namespace {

constexpr const char* kShaderVs     = "data/TsubuNova/Shader/vs_tsubunova";
constexpr const char* kShaderPs     = "data/TsubuNova/Shader/ps_tsubunova";
constexpr const char* kVolumeFolder = "data/TsubuNova/";    //!< Volume<i>.bytes を置く所
constexpr size_t      kMaxInstances = 512;                  //!< 同時に出せる数(超えたら一番古いループしないものから消す)

std::unique_ptr<ShaderVs> g_vs;
std::unique_ptr<ShaderPs> g_ps;
TsubuNovaDx::SceneGrab    g_grab;
bool                      g_use_volume     = true;
bool                      g_use_distortion = true;
bool                      g_variation      = true;
//! 体積の焼き込みのファイルの中身(エフェクトごとに 1 回だけ読み、出ているもので共有する)
std::vector<TsubuNovaDx::VolumeCache::Bytes> g_volume_files;
std::vector<bool>                            g_volume_tried;
//! エフェクトの広がり(cm)。測るのに少し時間がかかるので 1 回だけ
std::vector<f32> g_radius_cm;

bool ValidClip(int clip)
{
    return clip >= 0 && clip < TsubuNova::ClipCount;
}

f32 Dot(const float3& a, const float3& b)
{
    return static_cast<f32>(dot(a, b).x);
}

float3 Normalized(const float3& v, const float3& fallback)
{
    const f32 len = std::sqrt(Dot(v, v));
    return len > 1.0e-6f ? v / len : fallback;
}

f32 Rand01()
{
    return static_cast<f32>(std::rand()) / static_cast<f32>(RAND_MAX);
}

//! @brief axis を TsubuNova の Z(上)にした向きの組を作る。roll で Z の周りに回す
//! axis が +Y で roll が 0 の時、単位行列の SetMatrix と同じ向き(X = +Z(前)、Y = +X(右)、Z = +Y(上))
void Basis(const float3& axis, f32 roll, float3& ax, float3& ay, float3& az)
{
    az                 = Normalized(axis, float3(0.0f, 1.0f, 0.0f));
    const float3 front = std::abs(Dot(az, float3(0.0f, 0.0f, 1.0f))) < 0.9f ? float3(0.0f, 0.0f, 1.0f) : float3(0.0f, -1.0f, 0.0f);
    const float3 x0    = normalize(front - az * Dot(front, az));
    const float3 y0    = cross(az, x0);
    ax                 = x0 * std::cos(roll) + y0 * std::sin(roll);
    ay                 = cross(az, ax);
}

//! @brief 行列から、TsubuNova の X・Y・Z の向き(長さ 1)と倍率を取る
//! TsubuNova の X ← 行列の Z(前)、Y ← X(右)、Z ← Y(上)。(X,Y,Z)→(Y,Z,X) と同じ回し方なので鏡にならない
void FromMatrix(const matrix& m, f32 scale, TsubuFxObject::Instance& i)
{
    const float3 x = m.axisZ(), y = m.axisX(), z = m.axisY();
    const f32    lx = std::sqrt(Dot(x, x)), ly = std::sqrt(Dot(y, y)), lz = std::sqrt(Dot(z, z));
    i.pos   = m.translate();
    i.ax    = lx > 1.0e-6f ? x / lx : float3(0.0f, 0.0f, 1.0f);
    i.ay    = ly > 1.0e-6f ? y / ly : float3(1.0f, 0.0f, 0.0f);
    i.az    = lz > 1.0e-6f ? z / lz : float3(0.0f, 1.0f, 0.0f);
    i.scale = float3(lx, ly, lz) * scale;
}

bool EnsureShaders()
{
    if(!g_vs)
        g_vs = std::make_unique<ShaderVs>(kShaderVs);
    if(!g_ps)
        g_ps = std::make_unique<ShaderPs>(kShaderPs);
    return *g_vs >= 0 && *g_ps >= 0;
}

TsubuNovaDx::VolumeCache::Bytes VolumeFile(int clip)
{
    if(g_volume_files.size() != static_cast<size_t>(TsubuNova::ClipCount)) {
        g_volume_files.assign(TsubuNova::ClipCount, nullptr);
        g_volume_tried.assign(TsubuNova::ClipCount, false);
    }
    if(!g_volume_tried[clip]) {
        g_volume_tried[clip] = true;
        char path[MAX_PATH];
        sprintf_s(path, "%sVolume%d.bytes", kVolumeFolder, clip);
        g_volume_files[clip] = TsubuNovaDx::VolumeCache::ReadFile(path);
        if(!g_volume_files[clip]) {
            char msg[MAX_PATH + 64];
            sprintf_s(msg, "TsubuFx: %s が読めない。煙を生の粒で描く\n", path);
            OutputDebugStringA(msg);
        }
    }
    return g_volume_files[clip];
}

//! @brief 横から見た形をいくつかの時刻で作り、足元(原点)から一番遠い頂点までの距離を測る
f32 MeasureRadiusCm(int clip)
{
    const auto&                c = TsubuNova::Library[clip];
    const TsubuNova::Placement place(1.0f, c.Focus, c.Cast, false, TsubuNova::Vec{});
    const TsubuNova::View      view{
        TsubuNova::Vec{0.0f, 1.0f, 0.0f},
        TsubuNova::Vec{0.0f, 0.0f, 1.0f}
    };
    TsubuNovaDx::Builder builder;
    builder.Reset(c);
    f32 r2 = 0.0f;
    for(int k = 1; k <= 8; ++k) {
        builder.Build(c, c.Duration * static_cast<f32>(k) / 9.0f, view, place, nullptr, 1, 0.0f, [&](const TsubuNova::Vertex& v) {
            if(v.Energy > 0.0f)
                r2 = (std::max)(r2, v.Position.X * v.Position.X + v.Position.Y * v.Position.Y + v.Position.Z * v.Position.Z);
        });
    }
    return r2 > 1.0f ? std::sqrt(r2) : 100.0f;
}

TsubuFxObject* FindObject()
{
    return Scene::Object::Get<TsubuFxObject>().get();
}

TsubuFxObject* FindOrCreate()
{
    if(auto* fx = FindObject())
        return fx;
    return Scene::Object::Create<TsubuFxObject>("TsubuFx").get();
}

TsubuFxObject::Instance* FindInstance(TsubuFxObject* fx, u32 handle)
{
    if(!fx || handle == 0)
        return nullptr;
    for(auto& i : fx->instances_)
        if(i.id == handle)
            return &i;
    return nullptr;
}

TsubuFxObject::Instance* FindInstance(u32 handle)
{
    return FindInstance(FindObject(), handle);
}

//! @brief 出す(場所・向きは呼んだ側で決める)
TsubuFxObject::Instance* Spawn(int clip)
{
    if(!ValidClip(clip))
        return nullptr;
    auto* fx = FindOrCreate();
    if(!fx)
        return nullptr;
    if(fx->instances_.size() >= kMaxInstances) {
        auto it = std::find_if(fx->instances_.begin(), fx->instances_.end(), [](const TsubuFxObject::Instance& i) { return !TsubuNova::Library[i.clip].Loop; });
        if(it == fx->instances_.end())
            return nullptr;
        fx->instances_.erase(it);
    }
    TsubuFxObject::Instance inst;
    inst.id = fx->next_id_++;
    if(fx->next_id_ == 0)
        fx->next_id_ = 1;
    inst.clip    = clip;
    inst.builder = std::make_unique<TsubuNovaDx::Builder>();
    // 種を変えると粒の散り方が変わる(同じ火花が並んでも同じ形にならない)
    const unsigned seed = g_variation ? static_cast<unsigned>(std::rand()) * 7919u + inst.id * 104729u + 1u : 0u;
    inst.builder->Reset(TsubuNova::Library[clip], seed);
    if(TsubuNova::Library[clip].Baked) {
        inst.volume = std::make_unique<TsubuNovaDx::VolumeCache>();
        if(!inst.volume->Open(VolumeFile(clip)))
            inst.volume.reset();
    }
    fx->instances_.push_back(std::move(inst));
    return &fx->instances_.back();
}

//! @brief カメラの右・上(ワールド)。ビュー行列から取る
void CameraAxes(float3& right, float3& up)
{
    const MATRIX w = DxLib::MInverse(DxLib::GetCameraViewMatrix());
    right          = float3(w.m[0][0], w.m[0][1], w.m[0][2]);
    up             = float3(w.m[1][0], w.m[1][1], w.m[1][2]);
}

}    // namespace

namespace TsubuFx {

void Preload()
{
    FindOrCreate();    // シーンと一緒に消えるオブジェクトが、読んだシェーダーを Exit で捨てる
    EnsureShaders();
    for(int i = 0; i < TsubuNova::ClipCount; ++i) {
        RadiusCm(i);
        if(TsubuNova::Library[i].Baked)
            VolumeFile(i);
    }
}

int Find(std::string_view name)
{
    for(int i = 0; i < TsubuNova::ClipCount; ++i)
        if(name == TsubuNova::kClipNames[i])
            return i;
    return -1;
}

int Count()
{
    return TsubuNova::ClipCount;
}

const char* Name(int clip)
{
    return ValidClip(clip) ? TsubuNova::kClipNames[clip] : "";
}

f32 RadiusCm(int clip)
{
    if(!ValidClip(clip))
        return 100.0f;
    if(g_radius_cm.size() != static_cast<size_t>(TsubuNova::ClipCount))
        g_radius_cm.assign(TsubuNova::ClipCount, 0.0f);
    if(g_radius_cm[clip] <= 0.0f)
        g_radius_cm[clip] = MeasureRadiusCm(clip);
    return g_radius_cm[clip];
}

f32 Duration(int clip)
{
    return ValidClip(clip) ? static_cast<f32>(TsubuNova::Library[clip].Duration) : 0.0f;
}

bool IsLoop(int clip)
{
    return ValidClip(clip) && TsubuNova::Library[clip].Loop;
}

u32 Play(int clip, const float3& pos, const float3& axis, f32 scale, f32 roll)
{
    if(scale <= 0.0f)
        return 0;
    auto* inst = Spawn(clip);
    if(!inst)
        return 0;
    inst->pos   = pos;
    inst->scale = float3(scale);
    Basis(axis, roll < 0.0f ? Rand01() * 6.2831853f : roll, inst->ax, inst->ay, inst->az);
    return inst->id;
}

u32 Play(Clip clip, const float3& pos, const float3& axis, f32 scale, f32 roll)
{
    return Play(static_cast<int>(clip), pos, axis, scale, roll);
}

u32 Play(std::string_view name, const float3& pos, const float3& axis, f32 scale, f32 roll)
{
    return Play(Find(name), pos, axis, scale, roll);
}

u32 PlayRadius(int clip, const float3& pos, f32 radius, const float3& axis, f32 roll)
{
    if(!ValidClip(clip) || radius <= 0.0f)
        return 0;
    return Play(clip, pos, axis, radius / RadiusCm(clip), roll);
}

u32 PlayRadius(Clip clip, const float3& pos, f32 radius, const float3& axis, f32 roll)
{
    return PlayRadius(static_cast<int>(clip), pos, radius, axis, roll);
}

u32 PlayRadius(std::string_view name, const float3& pos, f32 radius, const float3& axis, f32 roll)
{
    return PlayRadius(Find(name), pos, radius, axis, roll);
}

u32 PlayMatrix(int clip, const matrix& world, f32 scale)
{
    auto* inst = Spawn(clip);
    if(!inst)
        return 0;
    FromMatrix(world, scale, *inst);
    return inst->id;
}

void Move(u32 handle, const float3& pos, const float3& axis)
{
    if(auto* i = FindInstance(handle)) {
        i->pos = pos;
        // 向きだけ合わせ、Z の周りの回り方は今のまま近いものにする
        const float3 az = Normalized(axis, i->az);
        float3       ax = i->ax - az * Dot(i->ax, az);
        if(Dot(ax, ax) < 1.0e-6f)    // 真逆に向きを変えた時など
            ax = i->ay - az * Dot(i->ay, az);
        i->az = az;
        i->ax = Normalized(ax, i->ax);
        i->ay = cross(i->az, i->ax);
    }
}

void Move(u32 handle, const float3& pos)
{
    if(auto* i = FindInstance(handle))
        i->pos = pos;
}

void SetMatrix(u32 handle, const matrix& world, f32 scale)
{
    if(auto* i = FindInstance(handle))
        FromMatrix(world, scale, *i);
}

void SetSpeed(u32 handle, f32 speed)
{
    if(auto* i = FindInstance(handle))
        i->speed = (std::max)(0.0f, speed);
}

void SetVisible(u32 handle, bool visible)
{
    if(auto* i = FindInstance(handle))
        i->visible = visible;
}

void Restart(u32 handle)
{
    if(auto* i = FindInstance(handle)) {
        i->time = 0.0f;
        i->builder->Reset(TsubuNova::Library[i->clip]);
    }
}

void Stop(u32 handle)
{
    auto* fx = FindObject();    // 終了の途中で作り直さないよう、探すだけ
    if(!fx || handle == 0)
        return;
    std::erase_if(fx->instances_, [handle](const TsubuFxObject::Instance& i) { return i.id == handle; });
}

void StopAll()
{
    if(auto* fx = FindObject())
        fx->instances_.clear();
}

bool IsPlaying(u32 handle)
{
    return FindInstance(handle) != nullptr;
}

f32 Time(u32 handle)
{
    auto* i = FindInstance(handle);
    return i ? i->time : 0.0f;
}

void SetUseVolume(bool use)
{
    g_use_volume = use;
}

void SetUseDistortion(bool use)
{
    g_use_distortion = use;
}

void SetVariation(bool use)
{
    g_variation = use;
}

int ActiveCount()
{
    auto* fx = FindObject();
    return fx ? static_cast<int>(fx->instances_.size()) : 0;
}

}    // namespace TsubuFx

TsubuFxObject::TsubuFxObject()  = default;
TsubuFxObject::~TsubuFxObject() = default;

bool TsubuFxObject::Init()
{
    Super::Init();
    instances_.clear();
    next_id_ = 1;
    return true;
}

void TsubuFxObject::Exit()
{
    instances_.clear();
    g_vs.reset();
    g_ps.reset();
    g_grab.Release();
    g_volume_files.clear();
    g_volume_tried.clear();
    Super::Exit();
}

void TsubuFxObject::Update()
{
    Super::Update();
    const f32 dt = GetDeltaTime();
    for(auto& i : instances_) {
        i.time           += dt * i.speed;
        const auto& clip  = TsubuNova::Library[i.clip];
        if(clip.Loop && clip.Duration > 0.0f && i.time >= clip.Duration)
            i.time = std::fmod(i.time, static_cast<f32>(clip.Duration));
    }
    std::erase_if(instances_, [](const Instance& i) {
        const auto& clip = TsubuNova::Library[i.clip];
        return !clip.Loop && i.time >= clip.Duration;
    });
}

void TsubuFxObject::LateDraw()
{
    Super::LateDraw();
    if(instances_.empty() || !EnsureShaders())
        return;

    float3 cam_right, cam_up;
    CameraAxes(cam_right, cam_up);

    // 歪みを使うエフェクトがあれば、エフェクトを描く前の画面を 1 回だけ写す(今の描画先 = HDR のテクスチャなど)
    int scene = -1;
    if(g_use_distortion) {
        for(auto& inst : instances_) {
            if(inst.visible && TsubuNovaDx::UsesSceneGrab(TsubuNova::Library[inst.clip])) {
                if(g_grab.CaptureCurrentTarget())
                    scene = g_grab.Graph();
                break;
            }
        }
    }

    // 体積の無いものはまとめて 1 回で描く。体積のあるものはテクスチャが違うので 1 つずつ描く
    static std::vector<VERTEX3DSHADER> shared, own;
    shared.clear();
    for(auto& inst : instances_) {
        if(!inst.visible)
            continue;
        const auto& clip   = TsubuNova::Library[inst.clip];
        const bool  cached = g_use_volume && inst.volume && inst.volume->Update(inst.time);
        auto&       vtx    = cached ? own : shared;
        if(cached)
            own.clear();

        // カメラの向きを TsubuNova の座標へ(向きの組は長さ 1 で直交しているので、内積で写せる)
        auto                       to_local = [&](const float3& v) { return TsubuNova::Vec{Dot(v, inst.ax), Dot(v, inst.ay), Dot(v, inst.az)}; };
        const TsubuNova::View      view{to_local(cam_right), to_local(cam_up)};
        const f32                  slope = TsubuNova::DiskSlope(view);
        const TsubuNova::Placement place(1.0f, clip.Focus, clip.Cast, false, TsubuNova::Vec{});
        const float3               sx = inst.ax * inst.scale.x, sy = inst.ay * inst.scale.y, sz = inst.az * inst.scale.z;
        inst.builder->Build(clip, inst.time, view, place, cached ? inst.volume.get() : nullptr, 1, 0.0f, [&](const TsubuNova::Vertex& v) {
            const float3 w = inst.pos + sx * v.Position.X + sy * v.Position.Y + sz * v.Position.Z;
            vtx.push_back(TsubuNovaDx::MakeVertex(v, DxLib::VGet(w.x, w.y, w.z), slope));
        });
        if(cached)
            TsubuNovaDx::DrawQuads(own, *g_vs, *g_ps, inst.volume->Graph(), scene);
    }
    TsubuNovaDx::DrawQuads(shared, *g_vs, *g_ps, -1, scene);
    DxLib::SetWriteZBuffer3D(TRUE);
}

CEREAL_REGISTER_TYPE(TsubuFxObject)
CEREAL_REGISTER_POLYMORPHIC_RELATION(Object, TsubuFxObject)
