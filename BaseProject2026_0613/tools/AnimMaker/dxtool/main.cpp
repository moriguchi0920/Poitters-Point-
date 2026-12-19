// anim tool: conv <in.fbx> <out.mv1>  |  view <model> <anim> <t1,t2,..(30fps frames)> <prefix> <yawdeg>
#include "DxLib.h"
#include <cstdio>
#include <string>
#include <vector>
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR cmd, int)
{
    ChangeWindowMode(TRUE); SetGraphMode(360, 360, 32); SetOutApplicationLogValidFlag(FALSE); SetAlwaysRunFlag(TRUE);
    SetZBufferBitDepth(32);
    if(DxLib_Init() == -1) return 1;
    char mode[16] = {}, a[512] = {}, b[512] = {}, c[256] = {}, d[256] = {}; float yaw = 90;
    sscanf(cmd, "%15s %511s %511s %255s %255s %f", mode, a, b, c, d, &yaw);
    FILE* lg = fopen("out/log.txt", "a");
    if(std::string(mode) == "conv") {
        int h = MV1LoadModel(a);
        int r = (h == -1) ? -9 : MV1SaveModelToMV1File(h, b);
        fprintf(lg, "conv %s -> %s : h=%d r=%d anims=%d total=%f\n", a, b, h, r, h==-1?-1:MV1GetAnimNum(h), h==-1?0.f:MV1GetAnimTotalTime(h,0));
        fclose(lg); DxLib_End(); return 0;
    }
    if(std::string(mode) == "dump") {
        // dump <model> <anim or -> <out.json> <animtime>
        int m = MV1LoadModel(a);
        int at = -1, an = -1;
        if(std::string(b) != "-") { an = MV1LoadModel(b); at = MV1AttachAnim(m, MV1GetAnimNum(an) > 1 ? 1 : 0, an, TRUE); MV1SetAttachAnimTime(m, at, (float)atof(d)); }
        FILE* o = fopen(c, "w");
        fprintf(o, "[\n");
        int n = MV1GetFrameNum(m);
        for(int i = 0; i < n; i++) {
            MATRIX bl = MV1GetFrameBaseLocalMatrix(m, i);
            MATRIX lm = MV1GetFrameLocalMatrix(m, i);
            MATRIX wm = MV1GetFrameLocalWorldMatrix(m, i);
            fprintf(o, "{\"i\":%d,\"name\":\"%s\",\"parent\":%d,\"mesh\":%d", i, MV1GetFrameName(m, i), MV1GetFrameParent(m, i), MV1GetFrameMeshNum(m, i));
            auto pm = [&](const char* k, MATRIX& M) { fprintf(o, ",\"%s\":[", k); for(int r=0;r<4;r++) for(int q=0;q<4;q++) fprintf(o, "%s%.6f", (r||q)?",":"", M.m[r][q]); fprintf(o, "]"); };
            pm("base", bl); pm("local", lm); pm("world", wm);
            fprintf(o, "}%s\n", i + 1 < n ? "," : "");
        }
        fprintf(o, "]\n"); fclose(o);
        fprintf(lg, "dump %s frames=%d at=%d\n", a, n, at); fclose(lg); DxLib_End(); return 0;
    }
    int m = MV1LoadModel(a), an = MV1LoadModel(b);
    MV1SetScale(m, VGet(0.11f, 0.11f, 0.11f));
    MV1SetRotationXYZ(m, VGet(0, yaw * DX_PI_F / 180, 0));
    int at = MV1AttachAnim(m, MV1GetAnimNum(an) > 1 ? 1 : 0, an, TRUE);
    float total = MV1GetAttachAnimTotalTime(m, at);
    fprintf(lg, "view %s m=%d an=%d at=%d total=%f num=%d\n", b, m, an, at, total, MV1GetAnimNum(an)); fclose(lg);
    std::vector<int> frames; { char* p = c; while(*p) { frames.push_back(atoi(p)); while(*p && *p != ',') p++; if(*p) p++; } }
    SetDrawScreen(DX_SCREEN_BACK); SetUseZBuffer3D(TRUE); SetWriteZBuffer3D(TRUE);
    SetCameraNearFar(1.0f, 2000.0f);
    SetCameraPositionAndTarget_UpVecY(VGet(0, 20, -52), VGet(0, 6, 0));
    for(int t : frames) {
        MV1SetAttachAnimTime(m, at, (float)t < total ? (float)t : total);
        ClearDrawScreen();
        DrawBox(0, 0, 360, 360, GetColor(70, 80, 95), TRUE);
        for(int i = -5; i <= 5; i++) { DrawLine3D(VGet(i*8.f,0,-40), VGet(i*8.f,0,40), GetColor(120,120,120)); DrawLine3D(VGet(-40,0,i*8.f), VGet(40,0,i*8.f), GetColor(120,120,120)); }
        DrawLine3D(VGet(0,0,0), VGet(0,0,15), GetColor(255,60,60)); // +Z
        MV1DrawModel(m);
        char s[64]; sprintf(s, "f%d/%.0f", t, total); DrawString(4, 4, s, GetColor(255,255,255));
        char out[512]; sprintf(out, "out/%s_%03d.png", d, t); SaveDrawScreenToPNG(0, 0, 360, 360, out);
        ScreenFlip();
    }
    DxLib_End(); return 0;
}
