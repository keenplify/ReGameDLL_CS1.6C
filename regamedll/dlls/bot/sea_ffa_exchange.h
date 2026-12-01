// SPDX-License-Identifier: MIT
#pragma once
#include <cstdio>
#include <cstring>

namespace SeaFfaChat {
// This UTF-8 source uses a BOM so older MSVC toolchains also recognize the input encoding.
struct Phrases { const char *country; const char *lines[9]; };
static const Phrases packs[] = {
    {"PH", {u8"%s o %s, anong trip mo?", u8"%s sakin", u8"%s pre", u8"%s para di na mag-isip", u8"tara %s tayo", u8"wag %s ulit pre", u8"%s tayo, tagal na rin nun", u8"sige %s muna", u8"sunod na yung %s"}},
    {"ID", {u8"pilih %s apa %s nih?", u8"gw pilih %s", u8"%s aja", u8"%s biar cepet", u8"yuk %s bareng", u8"jangan %s lagi woi", u8"udah lama ga main %s", u8"oke gas %s dulu", u8"abis itu %s ya"}},
    {"VN", {u8"chọn %s hay %s đây?", u8"tui chọn %s", u8"%s đi", u8"%s cho lẹ", u8"chơi %s chung nha", u8"lại %s nữa hả", u8"lâu rồi chưa chơi %s", u8"ừ thử %s trước", u8"rồi tới %s nha"}},
    {"MY", {u8"korang nak %s ke %s?", u8"aku pilih %s", u8"%s je", u8"%s la senang", u8"jom %s sama-sama", u8"jangan %s lagi weh", u8"lama tak main %s ni", u8"ok %s dulu", u8"lepas tu %s pulak"}},
    {"SG", {u8"%s or %s ah?", u8"i pick %s leh", u8"%s lah", u8"%s lor, easy", u8"can lah, %s together", u8"aiyo %s again ah", u8"long time never play %s sia", u8"ok can, %s first", u8"next one %s hor"}},
    {"TH", {u8"เอา %s หรือ %s ดี?", u8"ขอ %s", u8"%s ละกัน", u8"%s จบไวดี", u8"มาเล่น %s กัน", u8"ไม่เอา %s อีกนะ", u8"ไม่ได้เล่น %s นานละ", u8"งั้น %s ก่อน", u8"ต่อด้วย %s นะ"}},
    {"CN", {u8"想玩%s还是%s？", u8"我选%s", u8"来个%s", u8"%s吧，省事", u8"一起玩%s呀", u8"别又是%s啊", u8"好久没玩%s了", u8"那就先玩%s", u8"下把再玩%s"}}
};

static const char *const snowDepth[][9] = {
    {u8"gaano kalalim yung niyebe?", u8"hanggang bukong-bukong", u8"mababaw lang", u8"naiwan sapatos ko", u8"ingat ka pre", u8"talon ka para malaman mo", u8"mas malalim dun sa bakod", u8"isang paa muna", u8"wag mo isunod yung kabila"},
    {u8"saljunya sedalem apa?", u8"semata kaki", u8"cetek kok", u8"sepatu gw ilang satu", u8"pelan aja bro", u8"nyebur aja coba", u8"deket pagar lebih dalem", u8"gw tes sebelah kaki dulu", u8"yg satunya jangan ikut"},
    {u8"tuyết sâu không?", u8"tới mắt cá", u8"nông thôi", u8"mất một chiếc giày", u8"coi chừng trượt", u8"nhảy thử là biết", u8"sát hàng rào sâu hơn", u8"thử một chân trước", u8"giữ chân kia khô nha"},
    {u8"salji ni dalam mana?", u8"paras buku lali", u8"cetek je", u8"hilang kasut sebelah", u8"hati-hati weh", u8"terjun la baru tau", u8"dekat pagar lagi dalam", u8"aku cuba sebelah kaki dulu", u8"sebelah lagi simpan"},
    {u8"snow how deep sia?", u8"ankle deep lah", u8"shallow lor", u8"one shoe gone liao", u8"careful leh", u8"jump in then know lor", u8"by the fence deeper sia", u8"try one foot first lah", u8"other shoe keep dry hor"},
    {u8"หิมะลึกแค่ไหน", u8"ถึงข้อเท้า", u8"ตื้นๆ", u8"รองเท้าหายไปข้างนึง", u8"ระวังลื่นนะ", u8"โดดดูดิ", u8"ตรงรั้วลึกกว่า", u8"ลองเท้าข้างเดียวก่อน", u8"อีกข้างอย่าให้เปียกนะ"},
    {u8"雪有多深？", u8"到脚踝", u8"不深", u8"一只鞋没了", u8"小心滑啊", u8"跳进去试试呗", u8"围栏边更深", u8"我先伸一只脚", u8"另一只别弄湿了"}
};
static const char *const oldDemos[][9] = {
    {u8"may nagtatago ba ng demo?", u8"meron pa kong luma", u8"meron", u8"nasa lumang hard drive", u8"tinabi ko unang panalo natin", u8"burahin mo mga sablay mo", u8"puro final_final pangalan nung akin", u8"walang pangalan yung akin", u8"hanapin mo sa petsa"},
    {u8"demo lama masih disimpen?", u8"ada beberapa", u8"ada", u8"di hard disk jadul", u8"kemenangan pertama masih ada", u8"yang aim lu ngaco hapus aja", u8"folder gw namanya final_final", u8"punya gw ga dikasih nama", u8"cari pake tanggal aja"},
    {u8"còn giữ demo cũ không?", u8"còn vài trận", u8"còn", u8"trong ổ cứng cổ", u8"tui giữ trận thắng đầu", u8"xóa mấy pha bắn hụt đi", u8"thư mục tên final_final", u8"của tui chưa đặt tên", u8"tìm theo ngày đi"},
    {u8"korang simpan demo lama?", u8"ada lah sikit", u8"ada", u8"dalam hard disk purba", u8"aku simpan win pertama kita", u8"yang aim kelaut tu buang la", u8"folder aku nama final_final", u8"aku punya takde nama", u8"cari ikut tarikh"},
    {u8"old demos still got keep ah?", u8"got a few lah", u8"got", u8"old hard disk lor", u8"first win still got leh", u8"your whiffs delete lah", u8"my folder called final_final sia", u8"mine all no name leh", u8"sort by date lor"},
    {u8"ยังเก็บเดโมเก่าอยู่ปะ", u8"เหลือสองสามเกม", u8"เก็บ", u8"อยู่ในฮาร์ดดิสก์โบราณ", u8"เก็บตาแรกที่ชนะไว้", u8"ลบตอนยิงวืดเถอะ", u8"ของเราชื่อ final_final", u8"ของเราไม่มีชื่อเลย", u8"เรียงตามวันที่ดิ"},
    {u8"还留着以前的demo吗？", u8"还剩几场", u8"有", u8"在古董硬盘里", u8"咱们首胜那场还在", u8"打空的就删了吧", u8"我那文件夹叫最终最终版", u8"我的都没起名", u8"按日期找呗"}
};

inline int language(const char *country, const char *name) {
    for (int i = 0; i < 7; ++i)
        if (std::strcmp(country, packs[i].country) == 0) return i;
    unsigned hash = 2166136261u;
    for (const unsigned char *p = reinterpret_cast<const unsigned char *>(name); *p; ++p)
        hash = (hash ^ *p) * 16777619u;
    return int(hash % 7);
}

static const char *const classic[] = {"dust2", "inferno", "nuke", "train", "aztec", "cbble",
    "office", "italy", "tuscan", "mirage", "assault", "prodigy", "AK", "M4", "AWP", "Deagle",
    "USP", "Glock", "MP5", "Scout"};
static const char *const winter[] = {"aim_glacier", "fy_iceworld2k", "cs_office", "de_dust2_snow"};

// Carry both choices and the opening bot's language through every queued turn.
struct Topic {
    int locale = -1;
    bool snow = false, scripted = false;
    int first = 0, second = 1;
    bool render(int turn, char (&out)[91]) const {
        if (locale < 0 || locale >= 7 || turn < 0 || turn >= 9) return false;
        if (scripted) {
            const char *line = (snow ? snowDepth : oldDemos)[locale][turn];
            if (std::strlen(line) >= sizeof(out)) return false;
            std::strcpy(out, line);
            return true;
        }
        const auto names = snow ? winter : classic;
        const int count = snow ? sizeof(winter)/sizeof(*winter) : sizeof(classic)/sizeof(*classic);
        if (first < 0 || second < 0 || first >= count || second >= count || first == second) return false;
        const char *a = names[first], *b = names[second];
        // A rude answer rejects the alternative. All styles agree on the first choice.
        const int n = std::snprintf(out, sizeof(out), packs[locale].lines[turn],
            turn == 5 || turn == 8 ? b : a, b);
        return n > 0 && n < int(sizeof(out));
    }
};
}

