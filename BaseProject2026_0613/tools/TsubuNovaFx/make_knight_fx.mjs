// 騎士の必殺技「円形の斬撃」のエフェクト(TsubuNova)を作るレシピ
// 使い方: <TsubuNovaTool>\tools\node\node.exe make_knight_fx.mjs <TsubuNovaTool のフォルダ>
//   → <TsubuNovaTool>/effects/ に KnightCharge / KnightSlash / KnightHit の .tsubunova.json を書き出す
//   そのあと README.md の手順で kit を作り、ゲームへコピーする
//
// 単位は TsubuNova と同じ cm・秒、Z が上。キャラクターの身長(180cm)を基準に作り、
// ゲームでは PoittersPoint::TsubuNovaFx(0.11 倍)で出す。技の半径 32 = 約 290cm
import {pathToFileURL} from 'node:url';
import {writeFileSync} from 'node:fs';

const root = (process.argv[2] || 'F:/tabata/TsubuNovaTool').replace(/\\/g, '/');
const web = name => import(pathToFileURL(root + '/repo/web/' + name).href);
const {makeLayer: l} = await web('presets.mjs');
const {smoothKeys: curve} = await web('timing.mjs');
const {lookDefaults, validate, serializeProject} = await web('project.mjs');

const project = (name, duration, focus, span, layers, seed) =>
    validate({version: 1, name, duration, focus, span, seed, loop: false,
              look: {...lookDefaults, bloom: .9, contrast: 1.12}, layers});

// 光の色(金)。床が明るい石なので、白に近い芯 + 濃い金のふち
const GOLD = '#ffc24a', DEEP = '#ff7a12', PALE = '#fff3c4', WHITE = '#ffffff';
const RANGE = 290;    // 技の半径(cm)

// 出た瞬間が一番明るく、すぐ消える / 出し続ける動きを終わりへ向けて暗くする(Val の tsubunova/effects.mjs と同じ作り)
const fadeFast = curve('glow', [0, 1.6], [.25, 1], [1, 0]);
const fadeOut  = curve('glow', [0, 1], [.6, .8], [1, 0]);
const bounce   = {ground: true, bounce: .35, friction: .3, drag: .4};
// 石の床の粉(明るい床でも見えるよう、少し暗い砂色)

const effects = [
    // 溜め 0.6 秒: 周りから光が集まり、足元から立ちのぼる。地面に技の範囲の輪が浮かぶ
    project('KnightCharge', 0.9, 80, 420, [
        l('Gathering light', 'infall', PALE, GOLD, {count: 170, size: 1.3, glow: 1.7, life: .6, radius: 170, height: 150, spread: .55, trail: .14, offset: 10}),
        l('Rising aura', 'vortex', GOLD, DEEP, {count: 220, size: 1.1, glow: 1.5, life: .7, radius: 45, height: 200, turns: 1.2, spread: .25, trail: .18, keys: fadeOut}),
        l('Range ring', 'orbit', PALE, GOLD, {count: 220, size: 1.6, glow: 1.6, life: .7, radius: RANGE, height: 1, turns: .35, spread: .05, trail: .16, offset: 3,
                                            keys: curve('glow', [0, 0], [.5, .8], [.9, 1.6], [1, 0])}),
        l('Inner ring', 'orbit', GOLD, DEEP, {count: 120, size: 1.3, glow: 1.3, life: .7, radius: 70, height: 2, turns: -.8, spread: .2, trail: .2, offset: 3}),
        l('Converging arms', 'surge', PALE, GOLD, {count: 90, size: 1.4, glow: 1.4, life: .55, radius: 200, height: 40, trail: .2, offset: 20, delay: .05}),
        l('Flicker', 'drift', WHITE, GOLD, {count: 14, size: 7, glow: 2.2, life: .35, radius: 30, height: 140, shape: 'star', delay: .35}),
    ], 2201),

    // 斬った瞬間 1.2 秒: 白い火花が弾け、外へ火花が散る。回り終わる頃(0.5 秒)に、斬撃の残光(ゲームのコードで描く光の弧)に
    // 沿って光の粒がきらめいて消える。地面を叩く技ではないので、土煙・地面のひび・石は出さない
    // (霧の粒(shape mist)と wave(面)は DxLib では縁の硬い板に見えるため使わない)
    project('KnightSlash', 1.2, 60, 700, [
        l('Impact flash', 'nova', WHITE, PALE, {count: 70, size: 1.6, glow: 2.4, life: .22, radius: 130, height: 70, spread: .3, trail: .08, offset: 60}),
        l('Slash sparks', 'nova', PALE, DEEP, {count: 260, size: 1.2, glow: 1.9, life: .7, radius: RANGE + 40, height: 50, spread: .4, trail: .12, gravity: -420, offset: 90, physics: bounce}),
        l('Hot flecks', 'burst', WHITE, GOLD, {count: 60, size: 1.6, glow: 2.2, life: .25, radius: RANGE, height: 40, trail: .05, offset: 90}),
        l('Arc glints', 'orbit', WHITE, GOLD, {count: 60, size: 3.2, glow: 2.4, life: .5, radius: Math.round(RANGE * .86), height: 25, turns: .08, spread: .35, offset: 95, shape: 'star', delay: .55,
                                             keys: curve('glow', [0, 0], [.15, 1.4], [.6, .7], [1, 0])}),
        l('Arc dust', 'orbit', PALE, GOLD, {count: 160, size: 1.0, glow: 1.6, life: .6, radius: Math.round(RANGE * .86), height: 30, turns: .12, spread: .5, offset: 95, delay: .55,
                                           keys: curve('glow', [0, 0], [.2, 1], [1, 0])}),
    ], 3307),

    // 相手に当たった 0.6 秒(ローカルの Z = 吹き飛ぶ向き): 白い閃光・火花・輪
    project('KnightHit', 0.6, 0, 260, [
        l('Hit flash', 'drift', WHITE, PALE, {count: 5, size: 14, glow: 2.6, life: .18, radius: 6, height: 10, shape: 'star'}),
        l('Hit ring', 'nova', PALE, GOLD, {count: 50, size: 1.2, glow: 1.7, life: .22, radius: 90, height: 4, spread: .15, trail: .06, offset: 4}),
        l('Hit sparks', 'fountain', WHITE, DEEP, {count: 60, size: 1.2, glow: 1.7, life: .45, radius: 25, height: 140, spread: .7, trail: .07, gravity: -600, keys: fadeOut}),
    ], 4409),
];

for(const p of effects) {
    const file = root + '/effects/' + p.name + '.tsubunova.json';
    writeFileSync(file, serializeProject(p));
    console.log('wrote', file, 'layers', p.layers.length, 'particles', p.layers.reduce((n, x) => n + x.count, 0));
}
