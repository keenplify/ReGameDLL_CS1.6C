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

struct Reaction { const char *cue; const char *lines[7]; };
static const Reaction reactions[] = {
    {"got you back", {u8"bawi ako pre", u8"kebales juga", u8"trả được rồi", u8"dapat balas", u8"got you back lah", u8"ได้คืนละ", u8"这下扳回来了"}},
    {"caught you again", {u8"ikaw na naman pre", u8"ketemu lu lagi", u8"lại gặp ông nữa", u8"jumpa kau lagi", u8"you again sia", u8"เจออีกแล้ว", u8"怎么又是你呀"}},
    {"nade found you", {u8"sakto yung granada", u8"kena granat gw", u8"ăn lựu đạn rồi", u8"kena bom aku", u8"my nade found you lah", u8"ระเบิดถึงพอดี", u8"雷刚好落你那儿"}},
    {"knife got you", {u8"naabot ka ng kutsilyo", u8"kena piso nih", u8"dao tới nơi rồi", u8"pisau sampai dulu", u8"knife faster lah", u8"มีดถึงก่อน", u8"这刀够得着"}},
    {"you almost had me", {u8"konti na lang pre", u8"tipis banget itu", u8"suýt nữa là hạ được tui", u8"sikit lagi weh", u8"wah damn close", u8"เกือบไปแล้ว", u8"差一点就被你收了"}},
    {"that nade got me", {u8"sapul ako ng granada", u8"kena granat deh", u8"tui dính lựu đạn", u8"aku kena bom tu", u8"wah that nade got me sia", u8"โดนระเบิดเต็มๆ", u8"这雷吃满了"}},
    {"got knifed, fair", {u8"na-kutsilyo ako, ayos ah", u8"kena piso, jago juga", u8"bị dao hạ, chịu luôn", u8"kena pisau, padu weh", u8"kena knife, fair lah", u8"โดนมีด ยอมเลย", u8"被刀了，服了"}},
    {"im getting cooked", {u8"ginigisa na ko dito", u8"gw dibantai terus", u8"tui lên bảng suốt", u8"asyik kena tapau", u8"i kena cooked sia", u8"โดนยับเลย", u8"我都快被打熟了"}},
    {"still getting cooked", {u8"gisa pa rin ako pre", u8"masih jadi korban nih", u8"vẫn bị hành nè", u8"masih kena tapau", u8"still kena cooked leh", u8"ยังโดนยับอยู่", u8"还在挨揍呢"}},
    {"still doing alright", {u8"ok pa ko pre", u8"masih aman lah", u8"vẫn ổn mà", u8"ok lagi ni", u8"still can lah", u8"ยังไหวอยู่", u8"还顶得住"}},
    {"feeling good today", {u8"gaan ng kamay ko ngayon", u8"lagi enak aim gw", u8"hôm nay tay bén ghê", u8"aim menjadi hari ni", u8"today aim quite on sia", u8"วันนี้มือขึ้นแฮะ", u8"今天手感不错"}},
    {"nice shot", {u8"gandang tira pre", u8"mantap tembakannya", u8"bắn hay đó", u8"cantik tembakan tu", u8"nice shot sia", u8"ยิงสวย", u8"这枪漂亮"}},
    {"snowball found you", {u8"sapul ka ng niyebe", u8"kena bola salju tuh", u8"trúng bóng tuyết rồi", u8"kena bola salji tu", u8"snowball got you lah", u8"โดนก้อนหิมะแล้ว", u8"雪球砸中你啦"}},
    {"that snowball got me", {u8"aray, sapul ng niyebe", u8"aduh kena salju", u8"ăn nguyên cục tuyết", u8"aduh kena salji", u8"wah snowball to the face sia", u8"โดนหิมะเต็มหน้า", u8"这雪球正中我脸"}},
    {"lmao", {u8"tawang tawa ako pre", u8"wkwk ngakak", u8"cười xỉu", u8"lawak gila weh", u8"wah damn funny sia", u8"ขำเลย 555", u8"笑死我了"}},
    {"wp", {u8"wp pre", u8"wp bro", u8"hay", u8"wp weh", u8"wp", u8"สวย", u8"打得好"}},
    {"ez", {u8"ez pre", u8"ez", u8"dễ", u8"ez weh", u8"ez", u8"ชิล", u8"轻松"}},
    {"nt", {u8"nt pre", u8"nt", u8"suýt", u8"nt weh", u8"nt", u8"เกือบ", u8"差点"}},
    {"lol", {u8"haha", u8"wkwk", u8"haha", u8"haha", u8"lol", u8"555", u8"哈哈"}},
    {"thanks", {u8"salamat pre", u8"makasih", u8"cảm ơn nha", u8"tq weh", u8"thanks lah", u8"ขอบใจนะ", u8"谢啦"}},
    {"just spec replay after this", {u8"panoorin mo replay pre", u8"nonton demonya nanti", u8"xem lại demo đi", u8"tengok demo nanti", u8"watch demo later lah", u8"ลองดูเดโมดิ", u8"打完看回放呗"}},
    {"says you :D", {u8"ikaw pa nagsabi", u8"lu juga ngomong", u8"ông cũng nói được à", u8"kau pun sama", u8"you say one ah", u8"กล้าพูดนะ", u8"你还好意思说"}},
    {"you too :p", {u8"patay ka rin pre", u8"lu juga mati", u8"ông cũng nằm mà", u8"kau pun mati", u8"you also dead lah", u8"ก็ตายเหมือนกัน", u8"你也倒了啊"}},
    {"bro u really think ur good xd", {u8"angas mo naman pre", u8"pede amat lu", u8"tự tin thế ông", u8"yakin betul kau", u8"so confident sia", u8"มั่นใจจังนะ", u8"你挺自信啊"}},
    {"who put the bots on easy?", {u8"sino nag easy bots?", u8"siapa set bot easy?", u8"ai chỉnh bot dễ thế?", u8"siapa set bot easy?", u8"who set easy bots sia?", u8"ใครตั้งบอตง่ายเนี่ย", u8"谁把机器人调简单了"}},
    {"gl next game", {u8"bawi ka next game", u8"coba lagi nanti", u8"ván sau gỡ nha", u8"cuba lagi nanti", u8"next game lor", u8"ตาหน้าเอาใหม่", u8"下把加油"}},
    {"bro thinks we are trying lmao", {u8"akala mo seryoso na kami?", u8"lu kira kita serius?", u8"tưởng bọn này đánh thật à?", u8"kau ingat kita serius?", u8"you think we trying meh?", u8"คิดว่าเอาจริงเหรอ", u8"你以为我们认真了啊"}},
    {"choking*", {u8"kinabahan lang pre", u8"grogi tuh", u8"run tay rồi", u8"gelabah tu", u8"panic lah", u8"ลนเองดิ", u8"手抖了吧"}},
    {"score comeback", {u8"eh bakit %d-%d ka?", u8"kok lu %d-%d?", u8"thế sao ông %d-%d?", u8"habis tu kenapa kau %d-%d?", u8"then why you %d-%d sia?", u8"แล้วทำไมได้ %d-%d ล่ะ", u8"那你怎么打成%d-%d了"}},
    {"gg", {u8"gg pre", u8"gg bro", u8"gg anh em", u8"gg weh", u8"gg lah", u8"จีจี", u8"打得好"}},
    {"fair", {u8"pwede pre", u8"boleh juga", u8"cũng được", u8"boleh la", u8"can lah", u8"ได้อยู่", u8"行啊"}},
    {"go on", {u8"tuloy mo pre", u8"lanjut dong", u8"kể tiếp đi", u8"sambung la", u8"go on leh", u8"เล่าต่อดิ", u8"接着说呗"}},
    {"you reckon?", {u8"talaga ba pre?", u8"masa sih?", u8"thiệt hả?", u8"betul ke?", u8"sure boh?", u8"จริงดิ", u8"真的假的？"}},
    {"rink gets your vote", {u8"rink pala trip mo", u8"milih rink ya", u8"chọn sân băng hả", u8"kau pilih gelanggang eh", u8"rink ah, steady", u8"เลือกลานน้ำแข็งสินะ", u8"你投冰场一票啊"}},
    {"canal it is", {u8"kanal tayo kung ganun", u8"oke kanal aja", u8"vậy ra kênh nha", u8"jom ke terusan", u8"canal it is lor", u8"งั้นไปคลองกัน", u8"那就去运河吧"}},
    {"hey", {u8"uy pre", u8"halo bro", u8"chào nha", u8"hai weh", u8"hello lah", u8"หวัดดี", u8"哈喽"}},
    {"yes i'm a bot", {u8"oo, bot ako", u8"iya gw bot", u8"ừ tui là bot", u8"ya aku bot", u8"ya i'm a bot lah", u8"ใช่ เราเป็นบอต", u8"对，我是机器人"}},
    {"i'm here", {u8"nandito ako", u8"gw di sini", u8"tui đây", u8"aku kat sini", u8"here lah", u8"อยู่นี่", u8"我在呢"}},
    {"ping", {u8"%d ping, late ako pre", u8"ping %d, telat gw", u8"ping %d, trễ nhịp rồi", u8"ping %d, lambat weh", u8"%d ping, late sia", u8"ปิง %d ช้าไป", u8"延迟%d，慢半拍"}}
};

inline const char *reaction(const char *cue, int locale, bool snow) {
    if (locale < 0 || locale >= 7) return nullptr;
    if (snow && !std::strcmp(cue, "nade found you")) cue = "snowball found you";
    if (snow && !std::strcmp(cue, "that nade got me")) cue = "that snowball got me";
    for (const auto &row : reactions)
        if (!std::strcmp(cue, row.cue)) return row.lines[locale];
    return nullptr;
}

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

