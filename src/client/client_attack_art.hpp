#pragma once

#include <cstdint>
#include <string_view>

namespace bayou::client
{
// The impact sound and the first hit on the board land in the same
// 24-frame contact drawing (175 to 192.5 ms into a 420 ms swing).
inline constexpr float UnitContactSeconds = 0.18f;

// The offline artist and the live board share the point of release and
// palette. Coordinates are in a right-facing, 256px logical token square.
// 'pose' is the zero-based contact key. Bow sequences use that key to
// splice the loose between the draw and lowering poses.
// A second contact (when present) is a fraction of the finished animation.
enum class Strike
{
    Cut, Chop, Thrust, Claw, Bite, Crush, Saw, Arrow, Powder,
    Shock, Bolt, Spirit, Shatter, Solar, Nature, Thorn, Web,
    Gear, Flame, Chime, Venom, Mend, Blast
};

struct AttackArt
{
    std::string_view sheet;
    Strike strike;
    std::uint32_t color;
    int pose;
    float x, y, size, angle;
    float echo = 0.f;
    bool strikesLeft = false;
};

inline constexpr AttackArt UnitAttacks[] = {
    {"archduchessVespara-attack",   Strike::Solar,   0xffc237, 5, 240, 76,  69,-15},
    {"archivistMosswake-attack",    Strike::Nature,  0xccec4e, 4, 191, 93, 144, -6},
    {"ashenfang-attack",            Strike::Shock,   0x9d78ff, 7, 166, 37, 128,-20},
    {"birdieTheWise-attack",        Strike::Arrow,   0x8deee3, 4, 190, 94, 101, -9},
    {"blackPowderKeg-attack",       Strike::Blast,   0xff7b26,14, 128,187, 172,  0},
    {"blackthornAlchemist-attack",  Strike::Venom,   0xaff747, 5, 193, 87,  81,-12},
    {"blackthornAlchemist-attack01",Strike::Venom,   0xff9c38, 7, 190,108,  88, -9},
    {"blackthornAlchemist-attack02",Strike::Venom,   0x69f8b4, 5, 193, 87,  87, -9},
    {"blackthornDebtCollector-attack",Strike::Crush, 0xffb340, 5, 171, 93, 102, 22,.74f},
    {"blackthornEngineer-attack",   Strike::Cut,     0xff943e, 3, 174,130, 107, 15,.71f},
    {"blackthornForeman-attack01",  Strike::Chop,    0xffae45, 8, 190,108, 144,  5},
    {"blackthornForeman-attack02",  Strike::Chop,    0xffd455, 6, 191,121, 147, 25},
    {"blackthornLumberjack-attack", Strike::Chop,    0xffbd69, 5, 157,175, 133, 15},
    {"blightling-attack",           Strike::Spirit,  0xc765ff, 4, 128,129,  78,  0,.71f},
    {"bogSpearman-attack",          Strike::Thrust,  0xc7f39c, 5, 186,175, 106, -3},
    {"braunStonefist-attack",       Strike::Chop,    0xff8239, 7, 170,105, 131, 10},
    {"briarWhisperthorn-attack",    Strike::Bolt,    0x59dbff, 5, 151,136, 113, -6},
    {"bristlejack-attack",          Strike::Claw,    0xd44d9c, 5, 160,165,  83, 16,.72f},
    {"bullGator-attack",            Strike::Bite,    0xffb54b, 5, 197,129, 107,-18},
    {"caltheriel-attack",           Strike::Solar,   0xffbe4e, 4, 188,125,  58,-13},
    {"campPhysician-attack",        Strike::Mend,    0x7df5bc, 8, 156,128,  81,-12},
    {"clockworkGuardian-attack",    Strike::Gear,    0xffa942, 4, 161,103,  83,  0},
    {"crystalUnicorn-attack",       Strike::Shatter, 0x9cadff, 6, 229, 65,  97,-29},
    {"dark-fairy-attack",           Strike::Spirit,  0xff477b, 3, 128,135,  86,-10},
    {"delphineNettle-attack",       Strike::Thorn,   0xff6277, 4, 170,123, 113,-15},
    {"donellaOfTheMarsh-attack",    Strike::Bolt,    0x51dcff, 6, 164,144,  98,-11},
    {"duchessDewbell-attack",       Strike::Flame,   0xff884f, 3, 188,104,  78,-12},
    {"dukeLanternwing-attack",      Strike::Solar,   0xffb348, 4, 135,117, 110, -8,.76f},
    {"duskHarvester-attack",        Strike::Claw,    0xdf9740, 3, 208,111, 143, 18,.72f},
    {"echoLantern-attack",          Strike::Chime,   0x66d6ff, 5, 156,135, 127, -4},
    {"elliotGreentide-attack",      Strike::Spirit,  0x62cfff, 5, 172,112,  89, -5},
    {"erevanTheShadow-attack",      Strike::Cut,     0xf4804d, 7, 185,135, 120, 36},
    {"eyeblight-attack",            Strike::Spirit,  0xc35bff,11, 144,114, 121,  0},
    {"fairyCircle-attack",          Strike::Solar,   0xffce35,10, 123,181,  91,  0},
    {"fatherGrub-attack",           Strike::Chime,   0xf7ce8a, 5, 159, 44, 120,-10},
    {"feyMessenger-attack",         Strike::Bolt,    0xffb84f, 3, 174,145,  97,-10,.71f},
    {"fizzlewickGearwright-attack", Strike::Thrust,  0xffd377, 4, 186,127,  73, -9},
    {"fizzlewickGearwright_mounted-attack",Strike::Saw,0xff9930,3, 260, 82, 85,  0},
    {"gearJaw-attack",              Strike::Bite,    0xffb951, 5, 151,183,  68,-18},
    {"gildedCage-attack",           Strike::Shatter, 0x95ebff, 8, 128,173, 117,  0},
    {"glimmerStag-attack",          Strike::Thrust,  0x8ddefd, 5, 186,193, 112, 12},
    {"gloomFairy-attack",           Strike::Bolt,    0xc26dff, 5, 132,131,  83,-10},
    {"goblinAmbusher-attack",       Strike::Thrust,  0xbdf479, 4, 196,184,  92,-10},
    {"goblinSharpshooter-attack",   Strike::Powder,  0xffaa45, 3, 200,160,  97,  0},
    {"grask-attack",                Strike::Chop,    0xff8641, 5, 179,109, 152, -6,.74f},
    {"groveSister-attack",          Strike::Bolt,    0x5befff, 4, 171,125, 100, -6},
    {"heartshoot-attack",           Strike::Solar,   0xffed75, 3, 132,111,  68, -8,.69f},
    {"heartwoodSister-attack",      Strike::Mend,    0xe6fa6a, 4, 194,120,  98,-12},
    {"heartwoodTree-attack",        Strike::Nature,  0xacf55a,10, 149,131, 155,  0},
    {"hushkeeper-attack",           Strike::Bolt,    0xff6785, 4, 179,142,  96,  3},
    {"joniPumpernickel-attack",     Strike::Solar,   0x85eaff, 3, 133,151, 108,  0},
    {"juniperFlash-attack",         Strike::Shock,   0xb6dcff, 4, 183,116, 112, -5},
    {"ladyMirrorglace-attack",      Strike::Shatter, 0xd0a2ff, 7, 139,140, 128,  0},
    {"ladySilkmaw-attack",          Strike::Web,     0xffdeb3, 5, 206, 95,  78, -9},
    {"lordPallidThread-attack",     Strike::Spirit,  0xff5c91, 4, 199,110,  93, -9},
    {"lumberAutomaton-attack",      Strike::Saw,     0xffb242, 5, 251,118,  82,  0,.72f},
    {"maggieMudroot-attack",        Strike::Flame,   0xffae46, 4, 171,125,  75, -8},
    {"maggieMudroot_mounted-attack",Strike::Bite,    0xff942e, 6, 214,163, 111, -8},
    {"maggiesRecruit-attack",       Strike::Chop,    0xfac875, 8, 195,145, 152, 18},
    {"marrowind-attack",            Strike::Arrow,   0xc5f1cd, 5, 186,128, 119,  1},
    {"marshlandVeteran-attack",     Strike::Cut,     0x91d8ef, 7, 188,112, 146, 19},
    {"mirewatchInformant-attack",   Strike::Cut,     0x95c5ec, 6, 168,131, 118,-18},
    {"mog-attack",                  Strike::Chop,    0xf7ba5a, 7, 188,119, 148, 16},
    {"moonshadeStalker-attack",     Strike::Claw,    0xb079fc, 4, 212,158, 139,-18},
    {"mossyGiant-attack",           Strike::Crush,   0xe2d66e, 5, 235,140, 134, 16},
    {"mourningLight-attack",        Strike::Mend,    0xff85c6, 4, 126,170,  80,-10},
    {"nettleStarbright_mounted-attack",Strike::Bolt, 0xb1ed62, 4, 149, 91,  86,-14},
    {"nettleStarbright_unmounted-attack",Strike::Thrust,0x97ff69,6,161,165, 65,-8},
    {"nibsy-attack",                Strike::Shatter, 0xffb64c, 4,  89,173,  88, 16,.76f,true},
    {"pavoQuickstep-attack",        Strike::Chime,   0xffcb67, 5, 177,108,  88,-11},
    {"pipistrelVane-attack",        Strike::Cut,     0xdbbaff, 4, 170,122, 123, 16,.69f},
    {"princeVesper-attack",         Strike::Solar,   0xffc654, 5, 147,132,  77,-13},
    {"queenNyxara-attack",          Strike::Bolt,    0xff435d, 6, 190,110, 117,  4},
    {"quinberryLark-attack",        Strike::Chime,   0xff91df, 5, 168,132, 102, -9},
    {"reedBaelstone-attack",        Strike::Arrow,   0xffc560, 6, 188,102, 108, -6},
    {"remyCroche-attack",           Strike::Claw,    0xf1e257, 4, 193,143,  93, 15,.74f},
    {"resistanceSmuggler-attack",   Strike::Cut,     0x84e3e9, 4, 162,140, 100,-24},
    {"rowan-attack",                Strike::Cut,     0xffd25d, 6,  52,108, 145,  8,0,true},
    {"scooter-attack",              Strike::Chime,   0xedc283, 4, 144,177,  70,-15},
    {"sirChitinousVale-attack",     Strike::Chop,    0xad81f7, 5, 189,143, 147, 25},
    {"sisterHoneygrave-attack",     Strike::Flame,   0xffae41, 5, 142,121,  91, -6},
    {"starbloomKnight-attack",      Strike::Cut,     0x97e6ff, 5, 196,144, 155,-22},
    {"sunSprite-attack",            Strike::Solar,   0xffc342, 5, 165,138,  75, -9},
    {"swampTracker-attack",         Strike::Thrust,  0xdcec8a, 9, 188,173, 100,  3},
    {"swampTracker_mounted-attack", Strike::Bite,    0xd9df5a, 5, 169,180,  95,  1},
    {"sylvanChampion-attack",       Strike::Thrust,  0xffe483, 3, 224,161, 102,  1,.68f},
    {"sylvanEnchantress-attack",    Strike::Shatter, 0x8af1ff, 4, 132,109,  87,  0},
    {"sylvara-attack",              Strike::Thorn,   0xcbf45a, 6, 200,111, 158, 14},
    {"telosTheMerchant-attack",     Strike::Flame,   0xff9231, 4, 124,152, 106,  0},
    {"thaeronBaelstone-attack",     Strike::Spirit,  0xa389ff, 4, 173, 30,  88,-15},
    {"theChoir_large-attack",       Strike::Chime,   0xff674f, 5, 143,119, 146,  3},
    {"theChoir_med-attack",         Strike::Chime,   0xff4d93, 5, 167, 99, 116, -6},
    {"theChoir_small-attack",       Strike::Chime,   0xff9b38, 5, 134,179,  83,  0},
    {"theTockman-attack",           Strike::Gear,    0xffc544, 5, 191,135, 117,  0},
    {"theWeaver-attack",            Strike::Web,     0x9edefc, 5, 176,171, 108, -6},
    {"thornGriffin-attack",         Strike::Claw,    0xf5cb87, 3, 204,158, 127, 20,.72f},
    {"vaelorin-attack",             Strike::Spirit,  0xc9a0ff, 5, 172,120, 115,  0},
    {"vanyaBluewater-attack",       Strike::Cut,     0x59d9ff, 6,  83,124, 165,-23,0,true},
    {"victorGreyshard-attack",      Strike::Chop,    0xffac53, 5, 196,178, 169, 12,.78f},
    {"warden-attack",               Strike::Cut,     0x80e8ff, 3, 166,170, 167,  8,.70f},
    {"widowroot-attack",            Strike::Claw,    0xe8b440, 3, 230,150, 141, 13,.70f}
};

constexpr const AttackArt* attackArt(std::string_view path)
{
    path.remove_prefix(path.find_last_of("/\\")+1);
    if (path.ends_with(".png")) path.remove_suffix(4);
    for (const auto& art : UnitAttacks)
        if (art.sheet == path) return &art;
    return nullptr;
}
} // namespace bayou::client
