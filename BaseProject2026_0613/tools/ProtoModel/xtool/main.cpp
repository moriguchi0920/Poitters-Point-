// 仮モデル用の変換ツール(DxLib)。結果は今いるフォルダの xtool.log に追記する
//   conv <in.x> <out.mv1>                       .x を読み、光沢・法線テクスチャを本体の材質に付け直して .mv1 に保存
//   bake <model.mv1> <anim.mv1> <番号> <out.mv1>  アニメーションを骨ごとの行列に焼き直して .mv1 に保存
//   view <model> <anim|-> <時間> <out.png> <向き(度)>  モデルを1枚の画像に描く(見た目・アニメーションの確認用)
//   info <model>                                テクスチャと材質の一覧
#define NOMINMAX
#include <DxLib.h>
#include <cstdio>
#include <string>
#include <vector>
#include <functional>
#include <algorithm>
#include <cmath>

static int FindTexture(int m, const std::string& name)
{
    for(int i = 0; i < MV1GetTextureNum(m); ++i) {
        std::string p = MV1GetTextureColorFilePath(m, i);
        if(p.size() >= name.size() && p.compare(p.size() - name.size(), name.size(), name) == 0)
            return i;
    }
    return -1;
}

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR cmd, int)
{
    ChangeWindowMode(TRUE); SetGraphMode(480, 640, 32); SetOutApplicationLogValidFlag(FALSE); SetAlwaysRunFlag(TRUE);
    SetZBufferBitDepth(32); SetWindowVisibleFlag(FALSE);
    if(DxLib_Init() == -1) return 1;
    // 引数("" で囲んだ空白入りのパスもそのまま受け取れるように、CRT が分けた __argv を使う)
    auto arg = [](int i) { return (i < __argc) ? __argv[i] : ""; };
    const char *mode = arg(1), *a = arg(2), *b = arg(3), *c = arg(4), *d = arg(5);
    float yaw = static_cast<float>(atof(arg(6)));
    std::string md = mode;

    if(md == "info" || md == "conv") {
        FILE* o = fopen("xtool.log", "a");
        int m = MV1LoadModel(a);
        fprintf(o, "load %s -> %d\n", a, m);
        if(m != -1) {
            if(md == "conv") {
                for(int i = 0; i < MV1GetMaterialNum(m); ++i) {
                    int dif = MV1GetMaterialDifMapTexture(m, i);
                    if(dif < 0) continue;
                    std::string p = MV1GetTextureColorFilePath(m, dif);
                    auto at = p.find("_Diffuse");
                    if(at == std::string::npos) continue;
                    std::string base = p.substr(0, at);
                    auto slash = base.find_last_of("/\\");
                    if(slash != std::string::npos) base = base.substr(slash + 1);
                    int spc = FindTexture(m, base + "_Specular.png");
                    int nrm = FindTexture(m, base + "_Normal.png");
                    if(spc >= 0) MV1SetMaterialSpcMapTexture(m, i, spc);
                    if(nrm >= 0) MV1SetMaterialNormalMapTexture(m, i, nrm);
                    fprintf(o, "material %d %s: spc=%d nrm=%d\n", i, MV1GetMaterialName(m, i), spc, nrm);
                }
                int r = MV1SaveModelToMV1File(m, b);
                fprintf(o, "save %s -> %d\n", b, r);
            }
            for(int i = 0; i < MV1GetTextureNum(m); ++i) fprintf(o, "tex %d %s\n", i, MV1GetTextureColorFilePath(m, i));
            for(int i = 0; i < MV1GetMaterialNum(m); ++i)
                fprintf(o, "mat %d %s dif=%d spc=%d nrm=%d\n", i, MV1GetMaterialName(m, i), MV1GetMaterialDifMapTexture(m, i), MV1GetMaterialSpcMapTexture(m, i), MV1GetMaterialNormalMapTexture(m, i));
            fprintf(o, "frames=%d meshes=%d\n", MV1GetFrameNum(m), MV1GetMeshNum(m));
        }
        fclose(o); DxLib_End(); return 0;
    }

    if(md == "bake") {
        // bake <model.mv1> <anim.mv1> <animindex> <out.mv1>
        //  モデルにアニメーションを付けて 1 フレームごとに再生し、骨ごとのローカル行列をそのまま .x に書く。
        //  こうすると FBX の骨の初期回転(PreRotation)に頼らないアニメーションになり、.x から作ったモデルでも動く
        int m  = MV1LoadModel(a);
        int an = MV1LoadModel(b);
        int at = MV1AttachAnim(m, atoi(c), an, TRUE);
        float total = MV1GetAttachAnimTotalTime(m, at);
        int n = MV1GetFrameNum(m);
        int keys = (int)ceilf(total) + 1;
        std::string out = "xof 0303txt 0032\n\nAnimTicksPerSecond {\n 30;\n}\n\n";
        char buf[512];
        auto mat = [&](const MATRIX& M) {
            std::string s;
            for(int r = 0; r < 4; ++r)
                for(int q = 0; q < 4; ++q) { snprintf(buf, sizeof(buf), "%s%.6f", (r || q) ? "," : "", M.m[r][q]); s += buf; }
            return s + ";;";
        };
        // 骨の階層
        std::function<void(int, int)> frame = [&](int i, int depth) {
            std::string ind(depth, ' ');
            out += ind + "Frame " + MV1GetFrameName(m, i) + " {\n";
            out += ind + " FrameTransformMatrix { " + mat(MV1GetFrameBaseLocalMatrix(m, i)) + " }\n";
            for(int k = 0; k < n; ++k) if(MV1GetFrameParent(m, k) == i) frame(k, depth + 1);
            out += ind + "}\n";
        };
        for(int i = 0; i < n; ++i) if(MV1GetFrameParent(m, i) == -2) frame(i, 0);
        // キー
        std::vector<std::vector<MATRIX>> local(n, std::vector<MATRIX>(keys));
        for(int t = 0; t < keys; ++t) {
            MV1SetAttachAnimTime(m, at, std::min((float)t, total));
            for(int i = 0; i < n; ++i) local[i][t] = MV1GetFrameLocalMatrix(m, i);
        }
        out += "\nAnimationSet Anim {\n";
        for(int i = 0; i < n; ++i) {
            if(MV1GetFrameParent(m, i) == -2 && std::string(MV1GetFrameName(m, i)).find("mixamorig") == std::string::npos) continue;
            out += " Animation {\n  {" + std::string(MV1GetFrameName(m, i)) + "}\n  AnimationKey {\n   4;\n";
            snprintf(buf, sizeof(buf), "   %d;\n", keys); out += buf;
            for(int t = 0; t < keys; ++t) {
                snprintf(buf, sizeof(buf), "   %d;16;", t);
                std::string head = buf;
                out += head + mat(local[i][t]) + (t + 1 < keys ? ",\n" : ";\n");
            }
            out += "  }\n }\n";
        }
        out += "}\n";
        // いったん .x に書き、DxLib で読んで .mv1 にする(.x は消す)
        std::string mv1 = d;
        std::string xfile = mv1.substr(0, mv1.find_last_of('.')) + ".x";
        FILE* o = fopen(xfile.c_str(), "wb"); fwrite(out.data(), 1, out.size(), o); fclose(o);
        int h = MV1LoadModel(xfile.c_str());
        int r = (h == -1) ? -9 : MV1SaveModelToMV1File(h, mv1.c_str());
        remove(xfile.c_str());
        FILE* lg = fopen("xtool.log", "a");
        fprintf(lg, "bake %s idx=%s total=%.2f keys=%d -> %s h=%d r=%d anims=%d total=%.2f\n", b, c, total, keys, mv1.c_str(), h, r, h == -1 ? -1 : MV1GetAnimNum(h), h == -1 ? 0.0f : MV1GetAnimTotalTime(h, 0));
        fclose(lg);
        DxLib_End(); return 0;
    }

    if(md == "view") {
        int m = MV1LoadModel(a);
        if(std::string(b) != "-") {
            int an = MV1LoadModel(b);
            int at = MV1AttachAnim(m, MV1GetAnimNum(an) > 1 ? 1 : 0, an, TRUE);
            MV1SetAttachAnimTime(m, at, (float)atof(c));
        }
        SetDrawScreen(DX_SCREEN_BACK);
        SetBackgroundColor(90, 98, 115); ClearDrawScreen();
        SetUseZBuffer3D(TRUE); SetWriteZBuffer3D(TRUE);
        SetCameraNearFar(10.0f, 2000.0f);
        SetupCamera_Ortho(230.0f);
        float r = yaw * DX_PI_F / 180.0f;
        SetCameraPositionAndTarget_UpVecY(VGet(sinf(r) * -600.0f, 95.0f, cosf(r) * -600.0f), VGet(0, 95.0f, 0));
        SetLightDirection(VGet(0.4f, -0.6f, 0.7f));
        MV1SetPosition(m, VGet(0, 0, 0));
        MV1DrawModel(m);
        SaveDrawScreenToPNG(0, 0, 480, 640, d);
        DxLib_End(); return 0;
    }
    DxLib_End(); return 0;
}
