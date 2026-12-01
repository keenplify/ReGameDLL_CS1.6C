// SPDX-License-Identifier: MIT
// Team phrase parser ported from keenplify/yapb-comms at 76b82b5 (MIT).
#include "precompiled.h"
#include "competitive_banter.h"
#include "sea_ffa_exchange.h"
#include "bhop_race.h"
#include "bhop_training.h"
#include "bhop_match.h"
#include "competitive_site_camp.h"
#include "cs_bot_competitive.h"
#include "competitive_policy.h"
#include "competitive_execution.h"
#include "competitive_peek.h"
#include "competitive_away.h"
#include "competitive_ping.h"
#include "../../../query/query_packet.h"
#ifndef _WIN32
#include <dlfcn.h>
#endif
#include "competitive_team_order.h"
#include "competitive_team_allocation.h"
#include "competitive_tactical_comms.h"
#include "competitive_lagging_bot.h"
#include <cstdio>
#include <cmath>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#endif

namespace CompetitiveBots {
bool IsSilentSubstitute(CBasePlayer *player) {
 // YaPB uses ordinary CBasePlayer objects with FL_FAKECLIENT, whereas native
 // bots override IsBot(). Accept either without casting a YaPB player to CCSBot.
 if (!player || (!player->IsBot() && !(player->pev->flags & FL_FAKECLIENT))) return false;
 return !Q_strcmp(g_engfuncs.pfnInfoKeyValue(GET_INFO_BUFFER(player->edict()), "_16c_sub"), "1");
}
namespace {
cvar_t enabled = { "bot_competitive", "0", FCVAR_SERVER, 0.0f, nullptr };
cvar_t teamOrders = { "bot_team_orders", "1", FCVAR_SERVER, 0.0f, nullptr };
cvar_t textChat = { "bot_text_chat", "1", FCVAR_SERVER, 0.0f, nullptr };
cvar_t combatMovement = { "bot_combat_movement", "1", FCVAR_SERVER, 0.0f, nullptr };
cvar_t coverPeek = { "bot_cover_peek", "1", FCVAR_SERVER, 0, nullptr };
cvar_t rifleBuy = { "bot_rifle_buy", "1", FCVAR_SERVER, 0, nullptr };
cvar_t captainMode = { "bot_captain_mode", "1", FCVAR_SERVER, 0.0f, nullptr };
cvar_t pingComms = { "bot_ping_comms", "1", FCVAR_SERVER, 0.0f, nullptr };
cvar_t showLatency = { "bot_show_latency", "0", FCVAR_SERVER, 0.0f, nullptr };
cvar_t pingMin = { "bot_ping_min", "20", FCVAR_SERVER, 0.0f, nullptr };
cvar_t highPing = { "bot_lagging_bot_percent", "15", FCVAR_SERVER, 0, nullptr };
cvar_t mediumPing = { "bot_medium_ping_bot_percent", "25", FCVAR_SERVER, 0, nullptr };
cvar_t pingMax = { "bot_ping_max", "60", FCVAR_SERVER, 0.0f, nullptr };
cvar_t aiBridge = { "bot_ai_bridge", "0", FCVAR_SERVER, 0.0f, nullptr };
cvar_t queryHook = { "bot_enable_query_hook", "0", FCVAR_SERVER, 0.0f, nullptr };
cvar_t roundChat = { "bot_round_chat", "1", FCVAR_SERVER, 0.0f, nullptr };

using CompetitiveBotPolicy::Recipient;
struct Reply {
	bool active = false;
	bool teamOnly = false;
	bool tactical = false;
 bool conversational = false;
 int exchange = -1, exchangeTurn = 0;
 SeaFfaChat::Topic regionalTopic;
	bool planAnnouncement = false;
 unsigned planRevision = 0;
 bool captainReply = false;
 bool aceReply = false;
	int listenerSlot = 0, subjectSlot = 0;
	Recipient subject;
	Recipient speaker, listener;
	float issued = 0, due = 0, deadline = 0, typingStart = 0, lastTypingCheck = 0;
	unsigned round = 0;
	char text[91] = {};
	char aiToken[64] = {};
};
struct Slot {
	int userId = 0;
 int speechLocale = -1;
 float nextLocaleLookup = 0;
	float nextChat = 0;
	float nextOrder = 0;
	float nextPing = 0, nextComplaint = 0;
 int hurtActor=0,hurtId=0;float hurtAt=0;
 CompetitiveBotPolicy::ChatPartner partner;
 char question[91]={};
	Reply reply;
};
Slot slots[MAX_CLIENTS + 1];
CasualBanterSchedule casualBanter;
bool mobilityDecided[MAX_CLIENTS+1]={}, mobilityPreferred[MAX_CLIENTS+1]={};
CompetitiveBotPolicy::RunGunWindow runGunWindows[MAX_CLIENTS+1];
struct CoverPeek {
 CompetitiveBotPolicy::PeekCycle cycle;
 CompetitiveBotPolicy::PeekProgress progress;
 Vector exposed, covered, enemyEye;
 int enemyId = 0, shotClip = -1, volleySize = 1, detours = 0;
 float volleyUntil = 0;
 bool hasCover = false;
 float nextProbe = 0, expires = 0;
};
CoverPeek coverPeeks[MAX_CLIENTS+1];
int buyRoles[MAX_CLIENTS+1] = {};
bool eco[4] = {};
float nextTeamChat[4] = {};
float nextTeamPing[4] = {};
float nextComplaint[4] = {};
float humanCaptainUntil[4]={},lastHumanChat[4]={};
int humanLeaderSlot[4]={},humanLeaderId[4]={};
TacticalCommsGate tacticalGate[4];
float pingComplaintNext=0,placeNext[4][3]={},nextSpreeChat[4]={};
struct WatchOrder {int id=0;float expires=0;Vector goal {0,0,0};};
WatchOrder watches[MAX_CLIENTS+1];
struct Alias {char from[97]={},to[97]={};};
Alias aliases[256];int aliasCount=0;
struct Callout {char name[64]={};Vector point {0,0,0};};
Callout callouts[64];int calloutCount=0;
void LoadCallouts() {
 calloutCount=0;char dir[MAX_PATH],path[600];GET_GAME_DIR(dir);
 const char *map=STRING(gpGlobals->mapname);if(!map || strspn(map,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-")!=strlen(map))return;
 Q_snprintf(path,sizeof(path),"%s/maps/%s.bsp",dir,map);struct stat info;if(stat(path,&info))return;
 Q_snprintf(path,sizeof(path),"%s/addons/regamedll/callouts/%s.cfg",dir,map);FILE *file=fopen(path,"rb");if(!file)return;
 char line[256];long expected=0;size_t bytes=0;
 while(calloutCount<64 && fgets(line,sizeof(line),file) && (bytes+=strlen(line))<=32768) {
  if(sscanf(line,"bsp_size %ld",&expected)==1)continue;
  Callout entry;float x,y,z;char extra;
  if(sscanf(line,"%63s %f %f %f %c",entry.name,&x,&y,&z,&extra)!=4 || !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(z) || fabs(x)>32768 || fabs(y)>32768 || fabs(z)>32768)continue;
  if(strspn(entry.name,"abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")!=strlen(entry.name))continue;
  entry.point=Vector(x,y,z);callouts[calloutCount++]=entry;
 }
 fclose(file);if(expected!=info.st_size)calloutCount=0;
}

unsigned roundSerial = 0;
CompetitiveBotPolicy::Lifecycle lifecycle;
float nextFrame = 0;
char matchId[80] = {};

CBasePlayer *Player(int slot)
{
	if (slot < 1 || slot > gpGlobals->maxClients || slot > MAX_CLIENTS) return nullptr;
	auto *p = UTIL_PlayerByIndex(slot);
	return p && p->IsPlayer() && !p->IsDormant() ? static_cast<CBasePlayer *>(p) : nullptr;
}

struct LatencySlot {
 int userId = 0;
 int base = 0;
 int ping = 0, category=0, categoryBase=0;
 float nextComplaint=0;PingTemperament temperament=PingTemperament::Quiet;
 float nextSend = 0;
};
LatencySlot latency[MAX_CLIENTS + 1];
float nextLatency = 0, lastLatencyTime = -1;
bool latencyEnabled = false;
void RefreshLatency() {
 bool active = showLatency.value > 0;
 bool changed = active != latencyEnabled || gpGlobals->time < lastLatencyTime;
 lastLatencyTime = gpGlobals->time;
 if (!changed && gpGlobals->time < nextLatency) return;
 nextLatency = gpGlobals->time + 1.0f;
 latencyEnabled = active;
 int low = CompetitivePing::Bound(pingMin.value, 20);
 int high = CompetitivePing::Bound(pingMax.value, 60);
 if (high < low) high = low;
 for (int i=1; i<=gpGlobals->maxClients && i<=MAX_CLIENTS; ++i) {
  auto *p = Player(i);
  if (!p) { latency[i] = LatencySlot {}; continue; }
  auto &state = latency[i];
  int id = GETPLAYERUSERID(p->edict());
  if (state.userId != id || changed) { state = LatencySlot {}; state.userId = id; }
  if (!p->IsBot()) continue;
  // Keep FL_FAKECLIENT and authoritative identity. Only change the scoreboard hint.
  char *info = GET_INFO_BUFFER(p->edict());
  const bool substitute = !Q_strcmp(g_engfuncs.pfnInfoKeyValue(info, "_16c_sub"), "1");
  const char *wanted = active && !substitute ? "" : "1";
  if (Q_strcmp(g_engfuncs.pfnInfoKeyValue(info, "*bot"), wanted))
   SET_CLIENT_KEY_VALUE(i, info, "*bot", wanted);
  if (!active || substitute) { state.ping = 0; continue; }
  if(!state.categoryBase){int roll=RANDOM_LONG(0,99);state.category=roll<int(highPing.value)?1:roll<int(highPing.value+mediumPing.value)?2:0;state.categoryBase=state.category==1?RANDOM_LONG(120,220):state.category==2?RANDOM_LONG(60,90):1;state.temperament=pingTemperament(static_cast<CCSBot *>(p)->GetProfile()->GetAggression()>.7f?1:static_cast<CCSBot *>(p)->GetProfile()->GetAggression()<.35f?2:0,RANDOM_LONG(0,99));}
  if (state.base < low || state.base > high) state.base = RANDOM_LONG(low, high);
  state.ping = state.base + RANDOM_LONG(-2, 2);
  if (state.ping < low) state.ping = low;
  if (state.ping > high) state.ping = high;
  if((state.category==1 && highPing.value>0) || (state.category==2 && mediumPing.value>0))state.ping=laggingDisplayPing(state.categoryBase,RANDOM_LONG(state.category==1?-15:-8,state.category==1?15:8));
 }
}

Recipient Identity(CBasePlayer *p)
{
	return p ? Recipient { GETPLAYERUSERID(p->edict()), int(p->m_iTeam), bool(p->IsAlive()) } : Recipient {};
}

Slot &State(CBasePlayer *p)
{
	auto &state = slots[p->entindex()];
	int id = GETPLAYERUSERID(p->edict());
	if (state.userId != id) { state = Slot {}; state.userId = id; }
	return state;
}

bool CombatTeam(CBasePlayer *p) { return p && (p->m_iTeam == CT || p->m_iTeam == TERRORIST); }
bool Ffa() { return CSGameRules()->IsFreeForAll(); }
bool Flag(const char *name) { return CVAR_GET_FLOAT(name) > 0; }

bool CanHear(CBasePlayer *bot, CBasePlayer *human, bool teamOnly)
{
	return CombatTeam(bot) && human && !(human->pev->flags & (FL_FAKECLIENT | FL_PROXY))
		&& (!teamOnly || (!Ffa() && bot->m_iTeam == human->m_iTeam))
		&& (bool(bot->IsAlive()) == bool(human->IsAlive()))
		&& !CSGameRules()->m_VoiceGameMgr.PlayerHasBlockedPlayer(human, bot);
}

void ScheduleTyping(Reply &reply, float start)
{
 reply.typingStart = reply.lastTypingCheck = start;
 reply.due = start + CompetitiveBotPolicy::ReplyDelay(Q_strlen(reply.text), RANDOM_FLOAT(0.25f, 0.65f));
 reply.deadline = reply.due + (reply.tactical ? 3.0f : 15.0f);
}

bool Queue(CCSBot *bot, CBasePlayer *human, bool teamOnly, const char *line, bool tactical = false, bool answering = false)
{
	if (IsSilentSubstitute(bot) || !textChat.value || !CombatTeam(bot) || SimulatedAway(bot) || (teamOnly && Ffa())) return false;
	auto &state = State(bot);
	if (state.reply.active || (!answering && gpGlobals->time < state.nextChat)) return false;
	if (human && !CanHear(bot, human, teamOnly)) return false;
	Reply reply;
	reply.active = true;
	reply.teamOnly = teamOnly;
	reply.tactical = tactical;
	reply.speaker = Identity(bot);
	reply.listener = Identity(human);
	reply.listenerSlot = human ? human->entindex() : 0;
	reply.issued = gpGlobals->time;
	reply.round = roundSerial;
	Q_strlcpy(reply.text, line);
	ScheduleTyping(reply, gpGlobals->time + 0.25f);
	state.reply = reply;
	state.nextChat = gpGlobals->time + (human ? 2.0f : 10.0f);
	return true;
}

// One outstanding conversational request; native orders always remain authoritative.
char aiDirectory[512] = {};
float aiBusyUntil = 0;
unsigned aiSequence = 0;
void AiPath(char *out, size_t size, const char *file) {
 Q_snprintf(out, size, "%s/%s", aiDirectory, file);
}
bool AiDirectory() {
 if (*aiDirectory) return true;
 char game[256]; GET_GAME_DIR(game);
 Q_snprintf(aiDirectory, sizeof(aiDirectory), "%s/addons", game);
#ifdef _WIN32
 _mkdir(aiDirectory);
#else
 mkdir(aiDirectory, 0700);
#endif
 Q_strlcat(aiDirectory, "/regamedll");
#ifdef _WIN32
 _mkdir(aiDirectory);
#else
 mkdir(aiDirectory, 0700);
#endif
 Q_strlcat(aiDirectory, "/ai");
#ifdef _WIN32
 _mkdir(aiDirectory);
#else
 mkdir(aiDirectory, 0700);
#endif
 return true;
}
void CleanName(CBasePlayer *player, char (&out)[64]) {
 const char *name=player?STRING(player->pev->netname):"teammate";
 size_t used=0;
 for(const unsigned char *c=reinterpret_cast<const unsigned char *>(name);*c && used<63;++c)
  if(*c>=32 && *c!=127 && *c!='"' && *c!=';' && *c!='\\' && *c!='%' && *c!='{' && *c!='}') out[used++]=*c;
 out[used]=0;
 if(!used) Q_strlcpy(out,"teammate");
}
void AskAi(CCSBot *bot, CBasePlayer *human, bool teamOnly, const char *text, const char *kind="chat", CBasePlayer *subject=nullptr) {
 if (!aiBridge.value || !textChat.value || Completed() || gpGlobals->time < aiBusyUntil) return;
 auto &reply = State(bot).reply;
 if (!reply.active || !AiDirectory()) return;
 char clean[97] = {}; size_t used = 0;
 for (const unsigned char *c = reinterpret_cast<const unsigned char *>(text); *c && used < 96; ++c)
  if (*c >= 32 && *c != 127) clean[used++] = *c;
 char token[64]; Q_snprintf(token, sizeof(token), "%08x-%08x-%u", unsigned(RANDOM_LONG(1, 0x7fffffff)), unsigned(RANDOM_LONG(1, 0x7fffffff)), ++aiSequence);
 char tmp[600], target[600]; AiPath(tmp, sizeof(tmp), "request.tmp"); AiPath(target, sizeof(target), "request.tsv");
 FILE *f = fopen(tmp, "wb"); if (!f) return;
 char playerName[64],botName[64],subjectName[64];
 CleanName(human,playerName);CleanName(bot,botName);CleanName(subject?subject:human,subjectName);
 int written = fprintf(f, "3\t%s\t%d\t%d\t%s\t%s\t%d\t%s\t%d\t%d\t%s\t%s\t%s\t%s\t%s\t%u-%d-%d-%d-%d\n", token,
  bot->entindex()-1, human?human->entindex()-1:subject?subject->entindex()-1:bot->entindex()-1,
  teamOnly ? "team" : "all", Ffa() ? "ffa" : CVAR_GET_FLOAT("competitive_game_mode")==2 ? "arena" : "teams", int(bot->m_iTeam), STRING(gpGlobals->mapname),
  int(bot->pev->health), bot->m_iAccount, clean, kind, playerName, botName, subjectName, roundSerial, GETPLAYERUSERID(bot->edict()), human?GETPLAYERUSERID(human->edict()):0,bot->IsAlive(),human?human->IsAlive():0);
 bool closed = fclose(f) == 0;
#ifdef _WIN32
 remove(target);
#endif
 if (written <= 0 || !closed || rename(tmp, target)) { remove(tmp); return; }
 Q_strlcpy(reply.aiToken, token);
 ScheduleTyping(reply, gpGlobals->time + 7.0f);
 aiBusyUntil = gpGlobals->time + 8.0f;
}
void PollAi() {
 if (!aiBridge.value || !*aiDirectory) return;
 char path[600]; AiPath(path, sizeof(path), "reply.tsv");
 FILE *f = fopen(path, "rb"); if (!f) return;
 char data[256] = {}; size_t n = fread(data, 1, sizeof(data)-1, f);
 bool valid = !ferror(f) && feof(f); fclose(f); remove(path);
 if (!valid || !n || memchr(data, 0, n)) return;
 if (data[n-1] == '\n') data[--n] = 0;
 char *tab = strchr(data, '\t'); if (!tab) return;
 *tab++ = 0; size_t len = strlen(tab);
 if (!len || len > 90) return;
 for (const unsigned char *c = reinterpret_cast<unsigned char *>(tab); *c; ++c)
  if (*c < 32 || *c == 127 || *c == '"' || *c == ';' || *c == '\\' || *c == '%') return;
 for (auto &slot : slots) {
  auto &r = slot.reply;
  if (r.active && *r.aiToken && !strcmp(r.aiToken, data) && gpGlobals->time < r.typingStart) {
   Q_strlcpy(r.text, tab);
   ScheduleTyping(r, gpGlobals->time);
   aiBusyUntil = gpGlobals->time;
   r.aiToken[0] = 0; break;
  }
 }
}

void TeamLine(TeamName team, const char *line, bool tactical = false)
{
	if (Ffa() || gpGlobals->time < nextTeamChat[team]) return;
	for (int pass = 0; pass < 2; ++pass) for (int i = 1; i <= gpGlobals->maxClients; ++i) {
		auto *p = Player(i);
		if (p && p->IsBot() && bool(p->IsAlive()) == (pass == 0) && p->m_iTeam == team
			&& Queue(static_cast<CCSBot *>(p), nullptr, true, line, tactical)) {
			nextTeamChat[team] = gpGlobals->time + 3.0f;
			return;
		}
	}
}

bool Eligible(CCSBot *bot, CBasePlayer *human)
{
	return bot->m_iTeam == human->m_iTeam && bot->IsAlive()
		&& !bot->IsAttacking() && !bot->IsDefusingBomb()
		&& !bot->m_bIsVIP && bot->GetTask() != CCSBot::RESCUE_HOSTAGES
		&& bot->GetTask() != CCSBot::PLANT_BOMB && !bot->IsEscapingFromBomb();
}

// Resolve only actual NAV place names. Never guess which unlabelled zone is A/B.
CNavArea *Destination(TeamOrder order, const Vector &origin)
{
	const char *name = nullptr;
	switch (order) {
	case TeamOrder::LeaveB: case TeamOrder::GoA: case TeamOrder::AllA: case TeamOrder::RushA: case TeamOrder::RotateA: name = "BombsiteA"; break;
	case TeamOrder::LeaveA: case TeamOrder::GoB: case TeamOrder::AllB: case TeamOrder::RushB: case TeamOrder::RotateB: name = "BombsiteB"; break;
	case TeamOrder::AllMid: case TeamOrder::RushMid: case TeamOrder::WatchMid: name = "Middle"; break;
	case TeamOrder::WatchApps: name = "Apartments"; break;
	default: return nullptr;
	}
	CNavArea *best = nullptr;
	float distance = 1e30f;
	for (auto *area : TheNavAreaList) {
		const char *place = TheNavAreaGrid.IDToName(area->GetPlace());
		if (!place || Q_stricmp(place, name)) continue;
		float candidate = (*area->GetCenter() - origin).LengthSquared();
		if (candidate < distance) { best = area; distance = candidate; }
	}
 if(!best && name)for(int i=0;i<calloutCount;++i)if(!Q_stricmp(name,callouts[i].name)) {
  auto *area=TheNavAreaGrid.GetNearestNavArea(&callouts[i].point);
  if(area && (*area->GetCenter()-callouts[i].point).LengthSquared()<256*256)best=area;
 }
	return best;
}

bool Apply(CCSBot *bot, CBasePlayer *human, TeamOrder order, const char *text)
{
	if (!Eligible(bot, human)) return false;
	if (auto *area = Destination(order, bot->pev->origin)) {
		if (bot->IsBuying() || !bot->GetLastKnownArea()) return false;
		ShortestPathCost cost;
		if (NavAreaTravelDistance(bot->GetLastKnownArea(), area, cost) < 0) return false;
		bot->StopFollowing();
		bot->SetTask(CCSBot::SEEK_AND_DESTROY);
		bot->MoveTo(area->GetCenter(), FASTEST_ROUTE);
  ProtectHumanOrder(bot,45);
  if(order==TeamOrder::WatchMid || order==TeamOrder::WatchApps){auto &w=watches[bot->entindex()];w.id=GETPLAYERUSERID(bot->edict());w.goal=*area->GetCenter();w.expires=gpGlobals->time+45;}
		return true;
	}
	switch (order) {
	case TeamOrder::FollowMe: case TeamOrder::Trade:
		if (bot->IsBuying()) return false;
		bot->Follow(human); ProtectHumanOrder(bot); return true;
 case TeamOrder::Execute: case TeamOrder::Push: case TeamOrder::Rush: case TeamOrder::Swing: {
  Vector look=human->pev->v_angle;UTIL_MakeVectors(look);TraceResult tr;
  UTIL_TraceLine(human->EyePosition(),human->EyePosition()+gpGlobals->v_forward*600,ignore_monsters,human->edict(),&tr);
  Vector point=tr.vecEndPos;auto *area=TheNavAreaGrid.GetNearestNavArea(&point);if(!area || !bot->GetLastKnownArea())return false;
  ShortestPathCost cost;if(NavAreaTravelDistance(bot->GetLastKnownArea(),area,cost)<0)return false;
  bot->StopFollowing();bot->ForceRun(8);bot->MoveTo(area->GetCenter(),FASTEST_ROUTE);ProtectHumanOrder(bot);return true;
 }
 case TeamOrder::WatchBack: {
  if(bot->IsBuying())return false;Vector angle=human->pev->v_angle;angle.y+=180;UTIL_MakeVectors(angle);Vector back=human->EyePosition()+gpGlobals->v_forward*1000;
  if(!bot->TryToHide(bot->GetLastKnownArea(),45,150,true,true))return false;bot->SetLookAt("WatchBack",&back,PRIORITY_HIGH,45,false,5);ProtectHumanOrder(bot,45);return true;
 }
 case TeamOrder::Rotate: case TeamOrder::Retake: {
  const Vector *bomb=bot->GetGameState()->GetBombPosition();if(bot->m_iTeam!=CT || !bot->GetGameState()->IsBombPlanted() || !bomb)return false;
  auto *area=TheNavAreaGrid.GetNearestNavArea(bomb);if(!area)return false;bot->MoveTo(area->GetCenter(),FASTEST_ROUTE);ProtectHumanOrder(bot);return true;
 }
	case TeamOrder::Hold: case TeamOrder::HoldForMe: case TeamOrder::PlaySafe: case TeamOrder::Save:
		if (bot->IsBuying()) return false;
		ProtectHumanOrder(bot,15);return bot->TryToHide(bot->GetLastKnownArea(), 15.0f, 300.0f, true, true);
	case TeamOrder::Jump:
		return !bot->IsBuying() && (bot->pev->flags & FL_ONGROUND) && bot->Jump();
 case TeamOrder::Drop: case TeamOrder::DropWeapon:
  return RequestedDrop(bot,human,parseRequestedDropWeapon(text));

	default: return false;
	}
}

struct CaptainPlan {
 bool active=false,human=false;
 int leaderSlot=0,leaderId=0;
 unsigned revision=0, applied[MAX_CLIENTS+1]={};
 int ids[MAX_CLIENTS+1]={};
 bool independent[MAX_CLIENTS+1]={};
 TeamOrder roles[MAX_CLIENTS+1]={};
 float ready=0,nextDrive=0,stageStarted=0,slowUntil=0;
 bool staged=false;TeamOrder finish=TeamOrder::None;
};
CaptainPlan plans[4];
unsigned planRevision=0;
OpeningPlanGate openingPlans[4];
float captainRoundStarted=-1;
void ResetCaptains() {for(auto &p:plans) {p=CaptainPlan {};p.ready=gpGlobals->time+3;}}
bool PlanMember(CCSBot *bot) {
 return bot->IsAlive() && !bot->IsDefusingBomb() && !bot->IsEscapingFromBomb() && !bot->m_bIsVIP
  && bot->GetTask()!=CCSBot::PLANT_BOMB && bot->GetTask()!=CCSBot::RESCUE_HOSTAGES;
}
CCSBot *ElectCaptain(TeamName team) {
 CCSBot *best=nullptr;
 for(int i=1;i<=gpGlobals->maxClients;++i) {
  auto *p=Player(i);
  if(p && p->IsBot() && p->IsAlive() && p->m_iTeam==team
     && (!best || p->pev->frags>best->pev->frags)) best=static_cast<CCSBot *>(p);
 }
 return best;
}
bool MakePlan(CBasePlayer *leader,bool human,TeamAllocation allocation,TeamOrder single=TeamOrder::None,TeamOrder finish=TeamOrder::None) {
 auto team=leader->m_iTeam;CaptainPlan next;
 next.active=true;next.human=human;next.leaderSlot=leader->entindex();next.leaderId=GETPLAYERUSERID(leader->edict());
 next.revision=++planRevision;next.finish=finish;next.staged=finish!=TeamOrder::None;next.stageStarted=gpGlobals->time;
 int humans=0,bots=0;
 for(int i=1;i<=gpGlobals->maxClients;++i) {
  auto *p=Player(i);if(!p || !p->IsAlive() || p->m_iTeam!=team) continue;
  if(!p->IsBot()) ++humans;else ++bots;
 }
 int counts[3]={allocation.a,allocation.b,allocation.mid};
 TeamOrder routes[3]={TeamOrder::GoA,TeamOrder::GoB,TeamOrder::AllMid};
 if(single==TeamOrder::None) {
  if(allocation.a+allocation.b+allocation.mid!=humans+bots) return false;
  int largest=0;for(int i=1;i<3;++i) if(counts[i]>counts[largest]) largest=i;
  // Team split counts include living humans. Assign their intended group first;
  // human players remain free to move and are never controlled by the bot code.
  for(int i=0;i<humans;++i) {
   int selected=counts[largest]>0?largest:counts[0]>0?0:counts[1]>0?1:2;
   if(counts[selected]>0)--counts[selected];
  }
 }
 for(int scan=0;scan<=gpGlobals->maxClients;++scan) {
  int i=scan==0?leader->entindex():scan;
  if(scan!=0 && i==leader->entindex())continue;
  auto *p=Player(i);if(!p || !p->IsBot() || !p->IsAlive() || p->m_iTeam!=team) continue;
  TeamOrder order=single;
  if(order==TeamOrder::None) {
   int group=counts[0]>0?0:counts[1]>0?1:2;
   if(!human && p==leader) for(int route=0;route<3;++route) if(counts[route]>counts[group])group=route;
   if(counts[group]<=0) continue;
   order=routes[group];--counts[group];
  }
  auto *bot=static_cast<CCSBot *>(p);auto *area=Destination(order,bot->pev->origin);
  if(!area && !human) return false;
  if(finish!=TeamOrder::None) {
   auto *target=Destination(finish,p->pev->origin);if(!target)return false;
   ShortestPathCost cost;if(area && NavAreaTravelDistance(area,target,cost)<0)return false;
  }
  // A human call can fall back to following that human when place labels are absent.
  if(area && bot->GetLastKnownArea()) {
   ShortestPathCost cost;if(NavAreaTravelDistance(bot->GetLastKnownArea(),area,cost)<0) return false;
  }
  next.ids[i]=GETPLAYERUSERID(p->edict());next.roles[i]=order;
 }
 // Keep the C4 in a site group; swap roles rather than changing the split counts.
 for(int i=1;i<=gpGlobals->maxClients;++i) {
  auto *p=Player(i);if(!p || !p->IsBot() || !p->IsAlive() || p->m_iTeam!=team || !static_cast<CCSBot *>(p)->IsCarryingBomb())continue;
  if(next.roles[i]!=TeamOrder::AllMid || next.staged)continue;
  int replacement=0;
  for(int j=1;j<=gpGlobals->maxClients;++j)if(next.ids[j] && (next.roles[j]==TeamOrder::GoA || next.roles[j]==TeamOrder::GoB)) {
   if(!replacement || (next.roles[j]==TeamOrder::GoA && allocation.a>=allocation.b))replacement=j;
  }
  if(replacement){next.roles[i]=next.roles[replacement];next.roles[replacement]=TeamOrder::AllMid;}
  else next.roles[i]=allocation.b>allocation.a?TeamOrder::GoB:TeamOrder::GoA;
 }
 // Keep each choice stable through staged routes and leader replacements.
 for(int i=1;i<=gpGlobals->maxClients;++i) {
  auto *p=Player(i);if(!next.ids[i] || !p || !p->IsBot())continue;
  auto *bot=static_cast<CCSBot *>(p);
  next.independent[i]=CompetitiveExecution::TakesIndependentRoute(bot->GetProfile()->GetCompetitiveMmr(),RANDOM_FLOAT(0,1),p==leader,bot->IsCarryingBomb());
 }
 plans[team]=next;return true;
}
bool HumanCaptainCall(CBasePlayer *human,const char *text) {
 if(!captainMode.value || !Enabled() || Completed() || !RoundTacticsAllowed() || !human->IsAlive()) return false;
 char phrase[97];bool question=false;
 if(!normalizeTeamPhrase(text,phrase,question) || question) return false;
 TeamAllocation allocation;
 bool split=parseTeamAllocation(text,allocation);
 TeamOrder order=parseTeamOrder(text);
 if(!Q_strcmp(phrase,"a"))order=TeamOrder::GoA;
 if(!Q_strcmp(phrase,"b"))order=TeamOrder::GoB;
 bool site=order==TeamOrder::GoA || order==TeamOrder::GoB || order==TeamOrder::AllA || order==TeamOrder::AllB
  || order==TeamOrder::RushA || order==TeamOrder::RushB || order==TeamOrder::RotateA || order==TeamOrder::RotateB;
 if(!split && !site) return false;
 bool accepted=MakePlan(human,true,allocation,split?TeamOrder::None:order);
 if(accepted){humanCaptainUntil[human->m_iTeam]=gpGlobals->time+600;humanLeaderSlot[human->m_iTeam]=human->entindex();humanLeaderId[human->m_iTeam]=GETPLAYERUSERID(human->edict());}
 auto *bot=ElectCaptain(human->m_iTeam);
 if(bot && Queue(bot,human,true,accepted?"roger, moving together":"that split isn't available",true)) State(bot).reply.captainReply=true;
 return true;
}
// Recover the dropped objective before sending the team around another site route.
// Terrorists already know the loose C4 position through their radar.
void MaintainBombRecovery() {
 if(!RoundTacticsAllowed() || Completed() || CSGameRules()->IsFreezePeriod()
  || CSGameRules()->m_iRoundWinStatus!=WINSTATUS_NONE
  || TheCSBots()->GetScenario()!=CCSBotManager::SCENARIO_DEFUSE_BOMB
  || TheCSBots()->IsBombPlanted())return;
 auto *bomb=TheCSBots()->GetLooseBomb();if(!bomb)return;
 static float nextCheck=0;
 if(gpGlobals->time<nextCheck && nextCheck-gpGlobals->time<=1)return;
 nextCheck=gpGlobals->time+1;
 auto *goal=TheNavAreaGrid.GetNearestNavArea(&bomb->pev->origin);if(!goal)return;
 CCSBot *best=nullptr;float bestTravel=1e30f;
 for(int i=1;i<=gpGlobals->maxClients;++i) {
  auto *p=Player(i);if(!p || !p->IsBot() || !p->IsAlive() || p->m_iTeam!=TERRORIST)continue;
  auto *bot=static_cast<CCSBot *>(p);
  if(SimulatedAway(bot) || bot->IsBuying() || bot->IsCarryingBomb() || bot->IsBlind()
   || bot->IsAttacking() || bot->IsEnemyVisible() || bot->GetTimeSinceAttacked()<2
   || IsManagingGrenade(bot) || HasHumanOrder(bot) || !bot->GetLastKnownArea())continue;
  // Do not restart a working fetch each tick or swap runners as distances change.
  if(bot->IsFetchingBomb() && bot->HasPath())return;
  ShortestPathCost cost;
  float travel=NavAreaTravelDistance(bot->GetLastKnownArea(),goal,cost);
  if(travel>=0 && travel<bestTravel){best=bot;bestTravel=travel;}
 }
 if(best && !best->IsFetchingBomb()) {
  best->StopFollowing();best->Run();best->SetDisposition(CCSBot::ENGAGE_AND_INVESTIGATE);
  best->FetchBomb();
 }
}

struct SiteRotation {
 int id=0,target=0;unsigned round=0;
 float until=0,nextCheck=0;
 CompetitiveSiteCamp camp;
};
SiteRotation siteRotations[MAX_CLIENTS+1];
void MaintainSiteCamping() {
 for(int i=1;i<=gpGlobals->maxClients;++i) {
  auto *p=Player(i);if(!p || !p->IsBot())continue;
  auto *bot=static_cast<CCSBot *>(p);auto &s=siteRotations[i];
  int id=GETPLAYERUSERID(p->edict());
  if(s.id!=id || s.round!=roundSerial){s=SiteRotation {};s.id=id;s.round=roundSerial;}
  if(gpGlobals->time<s.nextCheck && s.nextCheck-gpGlobals->time<=1)continue;
  s.nextCheck=gpGlobals->time+1;
  bool eligible=bot->IsAlive() && RoundTacticsAllowed() && !Completed()
   && !CSGameRules()->IsFreezePeriod() && CSGameRules()->m_iRoundWinStatus==WINSTATUS_NONE
   && TheCSBots()->GetScenario()==CCSBotManager::SCENARIO_DEFUSE_BOMB
   && !TheCSBots()->IsBombPlanted() && !bot->IsCarryingBomb() && !bot->IsFetchingBomb()
   && !bot->IsDefusingBomb() && !bot->IsEscapingFromBomb() && !bot->IsBuying()
   && !bot->m_bIsVIP && !HasHumanOrder(bot) && !IsManagingGrenade(bot)
   && !SimulatedAway(bot) && bot->GetTask()!=CCSBot::PLANT_BOMB;
  // Enemy contact permits holding the site, including a short gap between sightings.
  bool enemy=bot->IsEnemyVisible() || bot->IsAttacking() || bot->GetTimeSinceAttacked()<3;
  auto *a=eligible?Destination(TeamOrder::GoA,bot->pev->origin):nullptr;
  auto *b=eligible?Destination(TeamOrder::GoB,bot->pev->origin):nullptr;
  int site=a && (*a->GetCenter()-bot->pev->origin).LengthSquared()<400*400?1:
   b && (*b->GetCenter()-bot->pev->origin).LengthSquared()<400*400?2:0;
  int target=s.camp.Update(gpGlobals->time,site,eligible,enemy);
  if(!eligible || enemy){s.target=0;continue;}
  if(s.target && (site==s.target || gpGlobals->time>=s.until))s.target=0;
  if(s.target)continue;
  if(!target || !bot->GetLastKnownArea())continue;
  auto *goal=target==1?a:b;if(!goal)continue;
  ShortestPathCost cost;
  if(NavAreaTravelDistance(bot->GetLastKnownArea(),goal,cost)<0)continue;
  bot->StopFollowing();bot->Run();bot->SetTask(CCSBot::SEEK_AND_DESTROY);
  bot->MoveTo(goal->GetCenter(),FASTEST_ROUTE);
  s.camp.Rotated(gpGlobals->time);s.target=target;s.until=gpGlobals->time+45;
  // Update the captain route too, otherwise it sends the bot straight back to A.
  auto &plan=plans[bot->m_iTeam];
  if(plan.ids[i]==id){plan.roles[i]=target==1?TeamOrder::GoA:TeamOrder::GoB;plan.applied[i]=plan.revision;}
 }
}

void MaintainCaptains() {
 if(!RoundTacticsAllowed()){ResetCaptains();return;}
 if(!captainMode.value || Completed() || CSGameRules()->m_iRoundWinStatus!=WINSTATUS_NONE
    || TheCSBots()->IsBombPlanted() || TheCSBots()->GetScenario()!=CCSBotManager::SCENARIO_DEFUSE_BOMB) return;
 if(!CSGameRules()->IsFreezePeriod() && captainRoundStarted<0)captainRoundStarted=gpGlobals->time;
 for(auto team:{TERRORIST,CT}) {
  auto &plan=plans[team];
  if(CSGameRules()->IsFreezePeriod()) {plan.ready=gpGlobals->time+2;continue;}
  auto *leader=Player(plan.leaderSlot);
  if(plan.active && (!leader || !leader->IsAlive() || leader->m_iTeam!=team || GETPLAYERUSERID(leader->edict())!=plan.leaderId)) {
   // Keep routes and applied revisions. A casualty changes who leads, not the plan.
   auto *replacement=ElectCaptain(team);
   plan.leaderSlot=replacement?replacement->entindex():0;
   plan.leaderId=replacement?GETPLAYERUSERID(replacement->edict()):0;
   plan.human=false;leader=replacement;
  }
  if(!plan.active) {
   if(!openingPlans[team].available(gpGlobals->time-captainRoundStarted)
      || gpGlobals->time<plan.ready || HasHumanCaptain(team) || gpGlobals->time-lastHumanChat[team]<3)continue;
   auto *captain=ElectCaptain(team);if(!captain)continue;
   int alive=0;for(int i=1;i<=gpGlobals->maxClients;++i) {auto *p=Player(i);if(p && p->IsAlive() && p->m_iTeam==team)++alive;}
   if(alive<2)continue;
   int style=RANDOM_LONG(0,2);TeamAllocation split;
   split.a=(alive*3+4)/5;split.b=style==1?0:alive-split.a;split.mid=alive-split.a-split.b;
   if(style==2 && split.b>1){--split.b;++split.mid;}
   bool accepted=false;char line[64]={};
   bool playingTime=team==TERRORIST && RANDOM_LONG(0,99)<10;
   if(team==TERRORIST) {
    int budget=0;for(int i=1;i<=gpGlobals->maxClients;++i){auto *p=Player(i);if(p && p->IsAlive() && p->m_iTeam==team && !p->m_rgpPlayerItems[PRIMARY_WEAPON_SLOT] && p->m_iAccount<=2000)++budget;}
    bool economical=eco[team] || TeamEco(team) || budget*2>=alive;
    auto attack=chooseAttackPlan(economical,CSGameRules()->m_iNumConsecutiveTerroristLoses,playingTime,RANDOM_LONG(0,99),RANDOM_LONG(0,3));
    if(attack!=AttackPlan::Split) {
     bool a=attack==AttackPlan::AllA || attack==AttackPlan::MidToA;
     bool mid=attack==AttackPlan::MidToA || attack==AttackPlan::MidToB;
     auto finish=a?TeamOrder::GoA:TeamOrder::GoB;
     split=a?TeamAllocation {alive,0,0}:TeamAllocation {0,alive,0};
     accepted=MakePlan(captain,false,split,mid?TeamOrder::AllMid:finish,mid?finish:TeamOrder::None);
     if(accepted)Q_snprintf(line,sizeof(line),mid?(a?"all mid to A":"all mid to B"):(a?"all A":"all B"));
    } else accepted=MakePlan(captain,false,split);
   } else accepted=MakePlan(captain,false,split);
   if(!accepted) {split={alive,0,0};accepted=MakePlan(captain,false,split);}
   if(!accepted) {split={0,alive,0};accepted=MakePlan(captain,false,split);}
   if(!accepted) {plan.ready=gpGlobals->time+5;continue;}
   if(!line[0])formatTeamAllocation(split,line,sizeof(line));
   if(playingTime)plan.slowUntil=gpGlobals->time+12;
   openingPlans[team].chosen=true;
   AnnouncePlan(captain,line,true);
   leader=captain;
  }
  if(gpGlobals->time<plan.nextDrive)continue;
  plan.nextDrive=gpGlobals->time+1;
  if(plan.slowUntil>0 && gpGlobals->time>=plan.slowUntil) {
   plan.slowUntil=0;
   for(int slot=1;slot<=gpGlobals->maxClients;++slot){auto *p=Player(slot);if(p && p->IsBot() && p->IsAlive() && p->m_iTeam==team && GETPLAYERUSERID(p->edict())==plan.ids[slot])static_cast<CCSBot *>(p)->Run();}
  }
  if(plan.staged) {
   int members=0,nearby=0;bool bombNearby=true;
   for(int slot=1;slot<=gpGlobals->maxClients;++slot) {
    auto *p=Player(slot);if(!p || !p->IsAlive() || !p->IsBot() || p->m_iTeam!=team || GETPLAYERUSERID(p->edict())!=plan.ids[slot] || CaptainPlanIndependent(static_cast<CCSBot *>(p)))continue;
    auto *middle=Destination(TeamOrder::AllMid,p->pev->origin);bool nearMiddle=middle && (*middle->GetCenter()-p->pev->origin).LengthSquared()<400*400;
    ++members;if(nearMiddle)++nearby;if(static_cast<CCSBot *>(p)->IsCarryingBomb() && !nearMiddle)bombNearby=false;
   }
   if(midStageReady(members,nearby,bombNearby,gpGlobals->time-plan.stageStarted)) {
    plan.staged=false;plan.revision=++planRevision;
    for(int slot=1;slot<=MAX_CLIENTS;++slot)if(plan.ids[slot])plan.roles[slot]=plan.finish;
   }
  }
  for(int i=1;i<=gpGlobals->maxClients;++i) {
   auto *p=Player(i);if(!p || !p->IsBot() || p->m_iTeam!=team || GETPLAYERUSERID(p->edict())!=plan.ids[i]) continue;
   auto *bot=static_cast<CCSBot *>(p);
   if(bot->IsFetchingBomb() || IsRotatingSites(bot))continue;
   if(bot->IsCarryingBomb() && (!plan.staged || bot->IsAtBombsite())) {
    if(!bot->IsAlive() || bot->IsAttacking() || bot->IsEnemyVisible() || bot->GetTimeSinceAttacked()<2
       || bot->IsBuying() || IsManagingGrenade(bot))continue;
    if(bot->IsAtBombsite()) {
     if(bot->GetTask()!=CCSBot::PLANT_BOMB){bot->StopFollowing();bot->SetTask(CCSBot::PLANT_BOMB);bot->PlantBomb();}
     continue;
    }
    // Once committed, let native planting/path recovery finish without reissuing MoveTo.
    if(bot->GetTask()==CCSBot::PLANT_BOMB && bot->IsMovingTo()
       && plan.applied[i]==plan.revision)continue;
    auto *start=bot->GetLastKnownArea();if(!start)continue;
    auto *site=Destination(plan.roles[i],bot->pev->origin);
    ShortestPathCost cost;
    const auto *zone=TheCSBots()->GetClosestZone(site?site:start,cost);
    const Vector *point=zone?TheCSBots()->GetRandomPositionInZone(zone):nullptr;
    if(!point)continue;
    auto *goal=TheNavAreaGrid.GetNearestNavArea(point);
    if(!goal || NavAreaTravelDistance(start,goal,cost)<0)continue;
    bot->StopFollowing();bot->SetTask(CCSBot::PLANT_BOMB);bot->Run();bot->MoveTo(point,FASTEST_ROUTE);
    plan.applied[i]=plan.revision;continue;
   }
   if((!PlanMember(bot) && !(plan.staged && bot->IsCarryingBomb() && bot->IsAlive())) || (HasHumanOrder(bot) && !plan.human) || bot->IsAttacking() || bot->IsEnemyVisible() || bot->GetTimeSinceAttacked()<2
      || (bot->IsBuying() && bot->CanPlayerBuy(false)) || IsManagingGrenade(bot) || PauseForTyping(bot))continue;
   if(CaptainPlanIndependent(bot)) {
    if(plan.applied[i]!=plan.revision) {
     bot->StopFollowing();bot->Idle();plan.applied[i]=plan.revision;
    }
    continue;
   }
   auto *area=Destination(plan.roles[i],bot->pev->origin);
   if(!area) {if(plan.human && leader && bot!=leader && !bot->IsFollowing())bot->Follow(leader);continue;}
   if((*area->GetCenter()-bot->pev->origin).LengthSquared()<180*180) continue;
   // Main groups stay close to their route's leader instead of trickling in alone.
   CCSBot *groupLeader=nullptr;
   for(int j=1;j<=gpGlobals->maxClients;++j) {
    auto *q=Player(j);
    if(q && q->IsBot() && q->IsAlive() && q->m_iTeam==team && plan.roles[j]==plan.roles[i]
       && !CaptainPlanIndependent(static_cast<CCSBot *>(q)) && GETPLAYERUSERID(q->edict())==plan.ids[j] && (!groupLeader || q->pev->frags>groupLeader->pev->frags))groupLeader=static_cast<CCSBot *>(q);
   }
   if(groupLeader && groupLeader!=bot && (groupLeader->pev->origin-bot->pev->origin).LengthSquared()>500*500)bot->Follow(groupLeader);
   else {
    if(plan.applied[i]==plan.revision && bot->IsMovingTo())continue;
    if(!bot->GetLastKnownArea())continue;
    ShortestPathCost cost;if(NavAreaTravelDistance(bot->GetLastKnownArea(),area,cost)<0)continue;
    bot->StopFollowing();bot->SetTask(CCSBot::SEEK_AND_DESTROY);
    if(plan.slowUntil>gpGlobals->time)bot->Walk();else bot->Run();
    bot->MoveTo(area->GetCenter(),plan.slowUntil>gpGlobals->time?SAFEST_ROUTE:FASTEST_ROUTE);
   }
   plan.applied[i]=plan.revision;
  }
 }
}

bool Word(const char *text, const char *word)
{
	size_t length = Q_strlen(word);
	if (!length) return false;
	for (const char *p = text; (p = Q_strstr(p, word)) != nullptr; ++p)
		if ((p == text || p[-1] == ' ') && (p[length] == 0 || p[length] == ' ')) return true;
	return false;
}
}

bool IsRotatingSites(CCSBot *bot) {
 const auto &s=siteRotations[bot->entindex()];
 return s.id==GETPLAYERUSERID(bot->edict()) && s.round==roundSerial && s.target!=0 && gpGlobals->time<s.until;
}

bool CaptainPlanIndependent(CCSBot *bot) {
 if(!Enabled() || !captainMode.value || !RoundTacticsAllowed() || Completed() || !bot
    || TheCSBots()->IsBombPlanted() || bot->m_iTeam<1 || bot->m_iTeam>2 || bot->IsCarryingBomb() || HasHumanOrder(bot))return false;
 const auto &plan=plans[bot->m_iTeam];const int slot=bot->entindex();
 return plan.active && plan.independent[slot] && plan.ids[slot]==GETPLAYERUSERID(bot->edict()) && slot!=plan.leaderSlot;
}
bool RoundTacticsAllowed() {
 // No managed phase cvar in standalone games: retain ordinary round tactics.
 auto *live=CVAR_GET_POINTER("competitive_match_live");
 return CompetitiveBotPolicy::RoundTacticsAllowed(Ffa(), CVAR_GET_FLOAT("competitive_game_mode")==1, live!=nullptr, live && live->value>0);
}

bool InitiatesChat(CCSBot *bot) {
 if(IsSilentSubstitute(bot))return false;
 char *info=GET_INFO_BUFFER(bot->edict());const char *style=g_engfuncs.pfnInfoKeyValue(info,"_16c_style");
 if(style && !Q_strcmp(style,"quiet"))return false;
 if(Ffa())return true;
 int role=0;for(int i=1;i<bot->entindex();++i){auto *p=Player(i);if(p && p->IsBot() && p->m_iTeam==bot->m_iTeam)++role;}
 return role<2;
}
bool AnnouncePlan(CCSBot *bot,const char *line,bool opening) {
 if(!RoundTacticsAllowed())return false;
 if(InitiatesChat(bot)) {
  if(!Queue(bot,nullptr,true,line,true))return false;
  State(bot).reply.planAnnouncement=opening;State(bot).reply.planRevision=plans[bot->m_iTeam].revision;State(bot).reply.captainReply=true;return true;
 }
 bot->Radio("%!MRAD_GO","#Go_go_go");return true;
}
bool SeaPublicFfa() {
 if (!Ffa() || !Flag("competitive_public_ffa")) return false;
 // The public worker labels its owned instances "SG | Winter FFA" or "SG | Molino FFA".
 const char *label = CVAR_GET_STRING("competitive_public_label");
 return label && (!strncmp(label, "SG |", 4) || !strncmp(label, "SEA |", 5));
}

int ExchangeLanguage(CCSBot *bot) {
 auto &slot = State(bot);
 if (slot.speechLocale >= 0 && gpGlobals->time < slot.nextLocaleLookup) return slot.speechLocale;
 char dir[MAX_PATH], path[600], country[3] = {};
 GET_GAME_DIR(dir);
 Q_snprintf(path, sizeof(path), "%s/addons/amxmodx/data/16c_ai_bot_identity.txt", dir);
 const char *name = STRING(bot->pev->netname);
 if (FILE *file = fopen(path, "r")) {
  char line[192], rosterName[32], code[3]; int slot;
  while (fgets(line, sizeof(line), file)) {
   if (sscanf(line, "%d %31s %*31s %2s", &slot, rosterName, code) == 3 &&
       slot == bot->entindex()-1 && !strcmp(rosterName, name)) {
    Q_strlcpy(country, code);
    break;
   }
  }
  fclose(file);
 }
 slot.speechLocale = SeaFfaChat::language(country, name);
 slot.nextLocaleLookup = gpGlobals->time + (country[0] ? 60.0f : 10.0f);
 return slot.speechLocale;
}

bool Speak(CCSBot *bot,CBasePlayer *listener,bool teamOnly,const char *line,bool tactical) {
 if (!bot || (!listener && !InitiatesChat(bot))) return false;
 if (!tactical && !teamOnly && SeaPublicFfa()) {
  const char *local = SeaFfaChat::reaction(line, ExchangeLanguage(bot), Flag("sw_toggle"));
  if (local) line = local;
 }
 return Queue(bot,listener,teamOnly,line,tactical);
}
bool Banter(CCSBot *bot,CBasePlayer *subject,bool teamOnly,const char *line) {
 bool humanPresent=false;
 for(int i=1;i<=gpGlobals->maxClients;++i){auto *p=Player(i);if(p && !p->IsBot() && CombatTeam(p)){humanPresent=true;break;}}
 if(!humanPresent)return false;
 if(!Speak(bot,nullptr,teamOnly,line))return false;
 auto &reply=State(bot).reply;
 if(subject){reply.subjectSlot=subject->entindex();reply.subject=Identity(subject);}
 // Fixed, mode-specific templates are seeded into the sidecar cache for free.
 // The queued line remains the fallback if no worker replies.
 // The bridge has English templates for these cue keys. Keep an authored regional reply intact.
 if (!SeaPublicFfa() || !SeaFfaChat::reaction(line, ExchangeLanguage(bot), Flag("sw_toggle")))
  AskAi(bot,nullptr,teamOnly,line,"banter",subject);
 return true;
}
// Each row is one conversation. The response follows the second speaker's roster style.
// Openers stay neutral; quiet bots can answer once, talkative pairs can go four turns.
struct WinterExchange {
 const char *opening, *normal, *quiet, *dry, *sweet, *rude, *talkative, *followup, *closing;
};
const WinterExchange winterExchanges[] = {
 {"rink or canal?", "canal for me", "rink", "whichever has railings", "both sound fun", "rink. easy choice", "canal, under the bridge", "i'd play either", "first to ten?"},
 {"did that bounce twice?", "off the door first", "twice", "door got an assist", "nice bank shot", "pure luck lol", "door then the stairs", "meant the first one", "keep the replay"},
 {"mittens or gloves?", "gloves, better grip", "gloves", "two oven mitts", "warm mittens please", "mittens are cursed", "gloves with hand warmers", "my fingers are toast", "trade you a warmer"},
 {"who packed these?", "probably the spawn guy", "no clue", "snowball department", "someone with cold hands", "whoever did owes me", "found a whole pile outside", "this one's all powder", "save it for close range"},
 {"lob over the rail?", "give it some height", "send it", "gravity has opinions", "you've got this", "just throw already", "aim above the far post", "ok that's pretty high", "watch the landing"},
 {"hot cocoa after?", "extra chocolate", "sure", "in this economy?", "i'll bring marshmallows", "better be hot", "yeah, big mug for me", "taking orders now", "put me down for two"},
 {"you hear that crunch?", "boots on fresh snow", "footsteps", "very stealthy snow", "love that sound", "yeah from miles away", "like walking on cornflakes", "there it goes again", "right by the steps"},
 {"best snow fort spot?", "behind those crates", "back corner", "indoors, ideally", "room for two here", "anywhere but mid", "stack it by the doorway", "needs a lookout", "i'll take first shift"},
 {"anyone keeping score?", "lost count ages ago", "nope", "snow is winning", "we're doing alright", "you sure you wanna know?", "counting bank shots only", "one more round then", "deal, last one"},
 {"how's my aim?", "bit to the left", "close", "wall looks terrified", "getting warmer", "poor wall", "try leading a little", "adjusting two pixels", "precision snowballing"},
 {"fresh tracks outside?", "straight down the lane", "two sets", "snow kept receipts", "tiny ones by spawn", "stop tracking me lol", "follow the zigzag ones", "ends at the corner", "mystery solved"},
 {"snowman needs a name", "call him frank", "bob", "unpaid goalie", "little frosty", "target practice", "captain snowboots obviously", "he needs a hat too", "dibs on the scarf"},
 {"lost my left glove", "check spawn", "by the steps", "it needed space", "i'll help look", "how'd you lose one?", "check inside your other glove", "found it in my pocket", "classic"},
 {"anyone good at sledding?", "steering's the hard part", "kinda", "trees always win", "i'll push!", "you'd hit the fence", "feet first, lean back", "i call front seat", "you steer then"},
 {"what's that whistle?", "wind through the fence", "just wind", "map's giving feedback", "sounds kinda nice", "your aim complaining", "heard it by the vent too", "same pitch again", "same note too"},
 {"my boots squeak", "mine do too", "heard that", "stealth upgrade", "little mouse boots!", "whole map knows", "left one's way louder", "only when i turn", "try turning right"},
 {"name my trick shot", "the snow hook", "the curl", "wide by design", "the little comet", "call it a miss", "the reverse mailbox", "writing that down", "royalties please"},
 {"ever catch snowflakes?", "on my sleeve", "sometimes", "too much paperwork", "the big ones!", "you have free time huh", "black gloves work best", "this one's a star", "quick before it melts"},
 {"my scarf keeps slipping", "double knot it", "tuck it in", "scarf wants out", "i'll hold the end", "skill issue scarf edition", "loop it under your collar", "there we go", "much better"},
 {"left or right stairs?", "take the left", "right", "whichever goes up", "i'll follow you", "pick one already", "right then cut across", "taking the scenic route", "meet you up top"},
 {"found a carrot", "snowman nose", "keep it", "loot table's wild", "give him a nose", "that's your loadout?", "save it for our snowman", "it's kinda crooked", "adds character"},
 {"how deep's the snow?", "ankle deep", "boots deep", "one missing shoe", "enough for snow angels", "jump in and check", "deeper by the fence", "testing with one foot", "keep the other dry"},
 {"ever play with a trackball?", "once at school", "once", "thumb day at the gym", "my dad had one", "that's cursed hardware", "had to clean the rollers", "mine collected crumbs", "free snack i guess"},
 {"someone stole my hat", "check the snowman", "look behind you", "hat changed teams", "borrow my spare", "even your hat left", "saw one on the railing", "that's my hat alright", "case closed"},
 {"good spot for an igloo?", "flat ground here", "by spawn", "planning permit first", "leave a little window", "build away from me", "behind the tall snowbank", "needs a tiny door", "duck on entry"},
 {"my chair keeps rolling", "lock the wheels", "rug helps", "new movement tech", "careful there", "brake with your feet", "mine rolls on every flick", "moving my mouse less", "chair nerf incoming"},
 {"pick a snow day song", "something slow", "lofi", "freezer hum", "the sleigh bell one", "anything but bells", "old menu music on loop", "i'll hum it", "wrong key already"},
 {"who drew that penguin?", "looks like chalk", "was me", "local wildlife", "it's adorable", "looks like a potato", "someone gave it eyebrows", "adding little feet", "now it can waddle"},
 {"one bounce challenge?", "off the floor?", "i'm in", "the floor accepts", "that sounds fun", "bet you miss", "corner banks count too?", "floor shots count", "house rules then"},
 {"found a frozen puddle", "watch your step", "slippery", "free skating lesson", "hold my sleeve", "don't faceplant", "slide past it sideways", "nearly stuck the landing", "judges give it six"},
 {"you keep old demos?", "a few classics", "some", "on a fossil drive", "saved our first win", "delete your whiffs", "got a folder called final_final", "mine are all untitled", "sort by embarrassment"},
 {"what's in the thermos?", "black tea", "coffee", "room temperature regret", "apple cider", "better not be soup", "peppermint hot chocolate", "smells like cinnamon", "secret ingredient"},
 {"what's a snowball worth?", "two pinecones", "a button", "market's frozen", "first one's free", "yours? nothing", "depends on the packing", "i've got pocket lint", "deal of the day"},
 {"best winter snack?", "warm pretzel", "cookies", "unfrozen bread", "fresh gingerbread", "anything but raisins", "toast with way too much butter", "break after this?", "saving you a seat"},
 {"my mousepad's sliding", "put cloth under it", "tape it", "second ice rink", "got spare tape here", "your desk has recoil", "mine did that on glass", "fixed it with a book", "hardcover buff"},
 {"found one tiny ski", "check for another", "just one?", "mouse commute", "for a little penguin!", "that's a popsicle stick", "build a little ski lift", "needs a matching pole", "toothpick should work"}
};
bool usedExchange[ARRAYSIZE(winterExchanges)] = {};

const char *ChatStyle(CCSBot *bot) {
 const char *style = g_engfuncs.pfnInfoKeyValue(GET_INFO_BUFFER(bot->edict()), "_16c_style");
 return style ? style : "";
}
bool CanExchange(CCSBot *bot) {
 return bot->IsAlive() && CombatTeam(bot) && !IsSilentSubstitute(bot) && !SimulatedAway(bot)
     && !bot->IsEnemyVisible() && !bot->IsAttacking() && bot->GetTimeSinceAttacked() >= 3;
}
bool StartExchange(CCSBot *speaker, bool regional, bool winter) {
 CBasePlayer *guest = nullptr;
 int guests = 0;
 for (int i=1; i<=gpGlobals->maxClients; ++i) {
  auto *p=Player(i);
  if (p && !p->IsBot() && CanHear(speaker,p,false) && RANDOM_LONG(1,++guests)==1) guest=p;
 }
 CCSBot *partner = nullptr;
 int candidates = 0;
 for (int i=1; i<=gpGlobals->maxClients; ++i) {
  auto *player = Player(i);
  if (!player || player==speaker || !player->IsBot()) continue;
  auto *bot = static_cast<CCSBot *>(player);
  if (!CanExchange(bot) || State(bot).reply.active || gpGlobals->time<State(bot).nextChat) continue;
  if (RANDOM_LONG(1,++candidates)==1) partner=bot;
 }
 if (!partner && !guest) return false;
 int topic=-1, available=0;
 SeaFfaChat::Topic local;
 char localized[91];
 const char *opening;
 if (regional) {
  local.locale = ExchangeLanguage(speaker);
  local.snow = winter;
  local.scripted = RANDOM_LONG(0,3) == 0;
  const int count = winter ? ARRAYSIZE(SeaFfaChat::winter) : ARRAYSIZE(SeaFfaChat::classic);
  const int split = 12; // Compare two maps or two weapons, never one of each.
  const int begin = !winter && RANDOM_LONG(0,1) ? split : 0;
  const int end = !winter && begin == 0 ? split : count;
  local.first = RANDOM_LONG(begin, end-1);
  local.second = RANDOM_LONG(begin, end-2);
  if (local.second >= local.first) ++local.second;
  if (!local.render(0, localized)) return false;
  opening = localized;
  topic = 0;
 } else {
  for (int i=0; i<int(ARRAYSIZE(winterExchanges)); ++i)
   if (!usedExchange[i] && RANDOM_LONG(1,++available)==1) topic=i;
  if (topic<0) return false;
  opening = winterExchanges[topic].opening;
 }
 if (guest && (!partner || RANDOM_LONG(0,2)==0)) {
  char name[64],line[91]; CleanName(guest,name);
  if (strlen(name) + strlen(opening) + 2 < sizeof(line)) Q_snprintf(line,sizeof(line),"%s, %s",name,opening);
  else Q_strlcpy(line,opening);
  if (!Speak(speaker,guest,false,line,false)) return false;
  State(speaker).reply.conversational=true;
  if (!regional) usedExchange[topic]=true;
  return true;
 }
 if (!Speak(speaker,nullptr,false,opening,false)) return false;
 if (!regional) usedExchange[topic]=true;
 auto &reply=State(speaker).reply;
 reply.regionalTopic=local;
 reply.exchange=topic;
 reply.subjectSlot=partner->entindex();
 reply.subject=Identity(partner);
 return true;
}
void ContinueExchange(CCSBot *speaker, const Reply &sent) {
 if (sent.exchange<0 || sent.exchangeTurn>=3 || Completed() || !roundChat.value || !textChat.value) return;
 auto *player=Player(sent.subjectSlot);
 if (!player || !player->IsBot() || !CompetitiveBotPolicy::SameRecipient(sent.subject,Identity(player))) return;
 auto *partner=static_cast<CCSBot *>(player);
 if (!CanExchange(partner) || !CanExchange(speaker) || TheCSBots()->IsBombPlanted()) return;
 const char *style=ChatStyle(partner);
 const auto &row=winterExchanges[sent.exchange];
 const char *line=row.followup;
 if (sent.exchangeTurn==0) {
  line=row.normal;
  if (!Q_strcmp(style,"quiet")) line=row.quiet;
  else if (!Q_strcmp(style,"dry")) line=row.dry;
  else if (!Q_strcmp(style,"sweet")) line=row.sweet;
  else if (!Q_strcmp(style,"rude")) line=row.rude;
  else if (!Q_strcmp(style,"talkative")) line=row.talkative;
 } else {
  if (!Q_strcmp(ChatStyle(speaker),"quiet") || !Q_strcmp(style,"quiet")) return;
  if (sent.exchangeTurn==2) {
   if (Q_strcmp(style,"talkative") && Q_strcmp(ChatStyle(speaker),"talkative")) return;
   line=row.closing;
  }
 }
 char localized[91];
 if (sent.regionalTopic.locale >= 0) {
  const int turn = sent.exchangeTurn == 0 ?
      (!strcmp(style,"quiet") ? 2 : !strcmp(style,"dry") ? 3 : !strcmp(style,"sweet") ? 4 :
       !strcmp(style,"rude") ? 5 : !strcmp(style,"talkative") ? 6 : 1) :
      (sent.exchangeTurn == 1 ? 7 : 8);
  if (!sent.regionalTopic.render(turn, localized)) return;
  line = localized;
 }
 if (!Queue(partner,nullptr,false,line,false,true)) return;
 auto &reply=State(partner).reply;
 reply.regionalTopic=sent.regionalTopic;
 reply.exchange=sent.exchange;
 reply.exchangeTurn=sent.exchangeTurn+1;
 reply.subjectSlot=speaker->entindex();
 reply.subject=Identity(speaker);
 // Read the previous line before stopping to type a response.
 ScheduleTyping(reply,gpGlobals->time+RANDOM_FLOAT(2.5f,6.5f));
}
void MaintainCasualBanter() {
 if(!textChat.value || !roundChat.value || Completed() || !casualBanter.due(gpGlobals->time))return;
 bool humanPresent=false;
 for(int i=1;i<=gpGlobals->maxClients;++i){auto *p=Player(i);if(p && !p->IsBot() && CombatTeam(p)){humanPresent=true;break;}}
 if(!humanPresent || TheCSBots()->IsBombPlanted())return;
 for(int i=1;i<=gpGlobals->maxClients;++i){
  auto *p=Player(i);if(!p || !p->IsBot() || !p->IsAlive())continue;
  auto *bot=static_cast<CCSBot *>(p);
  if(!InitiatesChat(bot) || SimulatedAway(bot) || bot->IsEnemyVisible() || bot->IsAttacking()
     || bot->GetTimeSinceAttacked()<3 || State(bot).reply.active || gpGlobals->time<State(bot).nextChat)continue;
  // Do not ask a model to escalate the tone. Normal Queue handles typing and mute/dead rules.
  const bool winter = CVAR_GET_FLOAT("sw_toggle") == 1;
  static char exchangeMap[64]={};
  const char *map=STRING(gpGlobals->mapname);
  if (Q_strcmp(exchangeMap,map)) { Q_strlcpy(exchangeMap,map); for(auto &used:usedExchange) used=false; }
  const bool regional = SeaPublicFfa();
  if ((winter || regional) && StartExchange(bot, regional, winter)) { casualBanter.sent(gpGlobals->time); break; }
  if (regional) continue;
  // Step through the fallback pool without repeating at each map start.
  static unsigned fallbackIndex = unsigned(RANDOM_LONG(0, 65535));
  if (Speak(bot, nullptr, false, casualBanterLine(fallbackIndex, winter), false)) {
   fallbackIndex += 17;
   casualBanter.sent(gpGlobals->time);
   AskAi(bot, nullptr, false, winter ? "winter" : "classic", "passive");
  }
  break;
 }
}
bool ReactToSpree(CBasePlayer *player,int kills) {
 // An opponent praising a 3k reads like team chat in free-for-all.
 if(!Enabled() || Completed() || Ffa() || !roundChat.value || !textChat.value || kills<3 || !CombatTeam(player))return false;
 bool ace=IsRoundAce(player);
 int channel=Ffa()?0:int(player->m_iTeam);if(!ace && gpGlobals->time<nextSpreeChat[channel])return false;
 char name[64],line[128];CleanName(player,name);
 // Personal reactions are separate from the two tactical reporter roles.
 for(int pass=0;pass<2;++pass)for(int i=1;i<=gpGlobals->maxClients;++i){
  auto *p=Player(i);if(!p || !p->IsBot() || !p->IsAlive() || (!Ffa() && p->m_iTeam!=player->m_iTeam) || ((p==player)!=(pass==1)))continue;
  char *info=GET_INFO_BUFFER(p->edict());const char *style=g_engfuncs.pfnInfoKeyValue(info,"_16c_style");if(style && !Q_strcmp(style,"quiet"))continue;
  if(p==player)Q_snprintf(line,sizeof(line),!RoundTacticsAllowed()?"%d in a row":"got %d this round",kills);
  else if(ace)Q_snprintf(line,sizeof(line),"nice ace, %s!",name);
  else Q_snprintf(line,sizeof(line),"nice %dk, %s!",kills,name);
  if(Banter(static_cast<CCSBot *>(p),player,true,line)){
   auto &reply=State(p).reply;reply.aceReply=ace && p!=player;
   reply.subjectSlot=player->entindex();reply.subject=Identity(player);
   nextSpreeChat[channel]=gpGlobals->time+8;return true;
  }
 }
 return false;
}
bool HasHumanCaptain(TeamName team) {
 if(team<1 || team>2)return false;
 int slot=plans[team].human?plans[team].leaderSlot:humanLeaderSlot[team],id=plans[team].human?plans[team].leaderId:humanLeaderId[team];
 auto *human=Player(slot);return human && !human->IsBot() && human->IsAlive() && human->m_iTeam==team && GETPLAYERUSERID(human->edict())==id && (plans[team].human || gpGlobals->time<humanCaptainUntil[team]);
}
bool Tactical(CCSBot *bot,const char *trigger,const char *radio) {
 if(!Enabled() || Completed() || Ffa() || !bot || !bot->IsAlive())return false;
 int team=bot->m_iTeam,index=tacticalPhraseIndex(trigger);
 if(team<1 || team>2 || !tacticalGate[team].available(gpGlobals->time,index))return false;
 int role=0;for(int i=1;i<bot->entindex();++i){auto *p=Player(i);if(p && p->IsBot() && p->IsAlive() && p->m_iTeam==team)++role;}
 bool chat=InitiatesChat(bot) && (role==0 || (role==1 && RANDOM_LONG(0,1))) && bot->GetTimeSinceAttacked()>=2;
 bool sent=false;
 if(chat && index>=0){int choice=(tacticalGate[team].previousVariant[index]+RANDOM_LONG(1,2))%3;sent=Queue(bot,nullptr,true,tacticalPhrases[index].variants[choice],true);if(sent)tacticalGate[team].previousVariant[index]=choice;}
 else {bot->Radio(radio);sent=true;}
 if(sent){tacticalGate[team].record(gpGlobals->time,index);if(chat)AskAi(bot,nullptr,true,State(bot).reply.text,"event");}
 return sent;
}
bool PingComplaint(CCSBot *bot,bool death) {
 if(!ShowsLatency() || !roundChat.value || gpGlobals->time<pingComplaintNext)return false;
 auto &s=latency[bot->entindex()];char *info=GET_INFO_BUFFER(bot->edict());
 const char *style=g_engfuncs.pfnInfoKeyValue(info,"_16c_style");
 int personality=bot->GetProfile()->GetAggression()<.35f?2:bot->GetProfile()->GetAggression()>.7f?1:0;
 auto mood=pingTemperamentForStyle(s.temperament,personality,style?style:"");
 if(!shouldComplainAboutPing(mood,s.ping,death,gpGlobals->time,s.nextComplaint,RANDOM_LONG(0,99)))return false;
 const char *format = SeaPublicFfa() ? SeaFfaChat::reaction("ping", ExchangeLanguage(bot), false) : "%d ping, rough timing";
 char line[80];Q_snprintf(line,sizeof(line),format,s.ping);
 if(!Queue(bot,nullptr,!death && !Ffa(),line))return false;
 s.nextComplaint=gpGlobals->time+RANDOM_FLOAT(90,150);pingComplaintNext=gpGlobals->time+30;return true;
}
void LoadAliases() {
 aliasCount=0;char dir[MAX_PATH],path[600];GET_GAME_DIR(dir);Q_snprintf(path,sizeof(path),"%s/addons/regamedll/team_aliases.cfg",dir);
 FILE *file=fopen(path,"rb");if(!file)return;
 char line[256];size_t bytes=0;
 while(aliasCount<256 && fgets(line,sizeof(line),file) && (bytes+=strlen(line))<=32768) {
  if(line[0]=='#' || line[0]==';' || !Q_strncmp(line,"//",2))continue;
  char *eq=strchr(line,'=');if(!eq)continue;*eq++=0;eq[strcspn(eq,"\r\n")]=0;
  bool question=false;Alias parsed;
  if(!normalizeTeamPhrase(line,parsed.from,question) || question || !normalizeTeamPhrase(eq,parsed.to,question) || question || parseTeamOrder(parsed.to)==TeamOrder::None)continue;
  aliases[aliasCount++]=parsed;
 }
 fclose(file);
}

void RegisterCVars()
{
	BhopTraining::Register();
	BhopMatch::Register();
	BhopRace::Register();
	RegisterGrenadeCVars(); RegisterTacticsCVars(); LoadAliases();
	CVAR_REGISTER(&highPing);CVAR_REGISTER(&mediumPing);CVAR_REGISTER(&combatMovement); CVAR_REGISTER(&coverPeek); CVAR_REGISTER(&rifleBuy); CVAR_REGISTER(&captainMode); CVAR_REGISTER(&pingComms); CVAR_REGISTER(&showLatency); CVAR_REGISTER(&pingMin); CVAR_REGISTER(&pingMax);
	CVAR_REGISTER(&aiBridge); CVAR_REGISTER(&queryHook); CVAR_REGISTER(&enabled); CVAR_REGISTER(&teamOrders); CVAR_REGISTER(&textChat); CVAR_REGISTER(&roundChat);
}
bool ShowsLatency() { return showLatency.value > 0; }
void UpdateLatency(const edict_t *recipient) {
 // Some clients open the scoreboard entirely client-side without forwarding IN_SCORE.
 // Keep their ping cache fresh with a bounded update instead of relying on that bit.
 if (!ShowsLatency() || !recipient || recipient->free || !recipient->pvPrivateData
     || (recipient->v.flags & (FL_FAKECLIENT | FL_PROXY))) return;
 int slot = ENTINDEX(recipient);
 if (slot < 1 || slot > MAX_CLIENTS) return;
 auto &state = latency[slot];
 if (gpGlobals->time < state.nextSend && state.nextSend - gpGlobals->time < 1) return;
 state.nextSend = gpGlobals->time + 0.25f;
 CompetitivePing::Packet packet;
 for (int i=1; i<=gpGlobals->maxClients && i<=MAX_CLIENTS; ++i) {
  auto *bot = Player(i);
  if (bot && bot->IsBot() && latency[i].userId == GETPLAYERUSERID(bot->edict()) && latency[i].ping > 0)
   packet.Add(unsigned(i-1), unsigned(latency[i].ping));
 }
 if (!packet.count) return;
 size_t length = packet.Finish();
 constexpr int svcPings = 17;
 MESSAGE_BEGIN(MSG_ONE_UNRELIABLE, svcPings, nullptr, const_cast<edict_t *>(recipient));
 for (size_t i=0; i<length; ++i) WRITE_BYTE(packet.bytes[i]);
 MESSAGE_END();
}
bool PlayerPingsEnabled() {
 return Enabled() && pingComms.value > 0
  && Flag("competitive_player_ping") && Flag("competitive_bot_reports");
}
void ReportEnemyPing(CCSBot *bot) {
 if (IsSilentSubstitute(bot) || !Enabled() || pingComms.value<=0 || !CombatTeam(bot)) return;
 auto &state = State(bot);
 if (gpGlobals->time < state.nextPing || gpGlobals->time < nextTeamPing[bot->m_iTeam]) return;
 auto *enemy = bot->GetEnemy();
 if (!enemy || !CombatTeam(enemy)) return;
 CompetitiveBotPolicy::Sighting sighting;
 sighting.enabled = true;
 sighting.completed = Completed();
 sighting.ffa = Ffa();
 sighting.freeze = CSGameRules()->IsFreezePeriod();
 sighting.roundOver = CSGameRules()->m_iRoundWinStatus != WINSTATUS_NONE;
 sighting.observerAlive = bot->IsAlive();
 sighting.opponentAlive = enemy->IsAlive();
 sighting.sameTeam = bot->m_iTeam == enemy->m_iTeam;
 sighting.observed = bot->IsEnemyVisible();
 sighting.protectedTarget = !TargetAllowed(enemy);
 sighting.observerFiring = ((bot->pev->button | bot->pev->oldbuttons) & IN_ATTACK) != 0;
 sighting.opponentFiring = ((enemy->pev->button | enemy->pev->oldbuttons) & IN_ATTACK) != 0;
 sighting.underPressure = bot->GetTimeSinceAttacked() < 2.0f;
 // Cheap gates precede the engine visibility trace. Memory/hearing alone never ping.
 sighting.visibleNow = true;
 if (!CompetitiveBotPolicy::SightingAllowed(sighting, gpGlobals->time, state.nextPing, nextTeamPing[bot->m_iTeam])) return;
 if (!bot->IsVisible(enemy, true)) return;
 int count=0,placeIndex=-1;const char *label=nullptr;
 auto *area=TheNavAreaGrid.GetNearestNavArea(&enemy->pev->origin);
 if(area && (*area->GetCenter()-enemy->pev->origin).Length2D()<450) {
  const char *name=TheNavAreaGrid.IDToName(area->GetPlace());
  if(name && !Q_stricmp(name,"BombsiteA")){label="a";placeIndex=0;}
  else if(name && !Q_stricmp(name,"BombsiteB")){label="b";placeIndex=1;}
  else if(name && !Q_stricmp(name,"Middle")){label="mid";placeIndex=2;}
  if(label)for(int i=1;i<=gpGlobals->maxClients;++i){auto *p=Player(i);if(!p || !p->IsAlive() || p->m_iTeam==bot->m_iTeam || !TargetAllowed(p) || !bot->IsVisible(p,true))continue;
   if((p->pev->origin-enemy->pev->origin).LengthSquared()>500*500)continue;auto *other=TheNavAreaGrid.GetNearestNavArea(&p->pev->origin);if(other && other->GetPlace()==area->GetPlace())++count;}
 }
 if(!label) {
  float nearest=450*450;int selected=-1;
  for(int i=0;i<calloutCount;++i){float d=(callouts[i].point-enemy->pev->origin).LengthSquared();if(d<nearest && (!Q_stricmp(callouts[i].name,"BombsiteA") || !Q_stricmp(callouts[i].name,"BombsiteB") || !Q_stricmp(callouts[i].name,"Middle"))){nearest=d;selected=i;}}
  if(selected>=0){const auto &callout=callouts[selected];placeIndex=!Q_stricmp(callout.name,"BombsiteA")?0:!Q_stricmp(callout.name,"BombsiteB")?1:2;label=placeIndex==0?"a":placeIndex==1?"b":"mid";
   for(int i=1;i<=gpGlobals->maxClients;++i){auto *p=Player(i);if(p && p->IsAlive() && p->m_iTeam!=bot->m_iTeam && TargetAllowed(p) && (p->pev->origin-callout.point).LengthSquared()<450*450 && bot->IsVisible(p,true))++count;}
  }
 }
 bool reported=false;
 if(InitiatesChat(bot) && count>=2 && placeIndex>=0 && gpGlobals->time>=placeNext[bot->m_iTeam][placeIndex]) {
  char line[48];Q_snprintf(line,sizeof(line),"%d %s",count,label);reported=Queue(bot,nullptr,true,line,true);
  if(reported)placeNext[bot->m_iTeam][placeIndex]=gpGlobals->time+12;
 }
 if(reported){state.nextPing=gpGlobals->time+12;nextTeamPing[bot->m_iTeam]=gpGlobals->time+5;return;}
 if(!PlayerPingsEnabled()){bot->Radio("%!MRAD_ENEMYSPOT","#Enemy_spotted");state.nextPing=gpGlobals->time+12;nextTeamPing[bot->m_iTeam]=gpGlobals->time+5;return;}
 char command[80];
 // Same server-only endpoint as YaPB. The core revalidates this and owns marker expiry,
 // team visibility, static target location, sounds and the managed 16CPing HUD message.
 Q_snprintf(command, sizeof(command), "16competitive_bot_report %d %d 2\n", bot->entindex(), enemy->entindex());
 SERVER_COMMAND(command);
 state.nextPing = gpGlobals->time + 12.0f;
 nextTeamPing[bot->m_iTeam] = gpGlobals->time + 5.0f;
}

bool Enabled() { return enabled.value > 0; }
bool Completed() { return Enabled() && (lifecycle.completed || Flag("competitive_match_completed")); }
bool Saving(CCSBot *bot) { return Enabled() && CombatTeam(bot) && (eco[bot->m_iTeam] || TeamEco(bot->m_iTeam)); }

bool TargetAllowed(CBasePlayer *player)
{
	return player && player->IsAlive() && player->pev->takedamage != DAMAGE_NO
		&& !(player->pev->flags & (FL_NOTARGET | FL_GODMODE)) && !(player->pev->effects & EF_NODRAW)
		&& (player->CSPlayer()->m_flSpawnProtectionEndTime <= gpGlobals->time || (Ffa() && player->IsBot()));
}

bool SimulatedAway(CCSBot *bot)
{
 if (!bot || !bot->IsBot()) return false;
 // Cvars persist across map changes. Cache bindings; when the core is absent,
 // retry at most once a second and tolerate the map clock restarting at zero.
 static cvar_t *owner = nullptr, *until = nullptr, *mode = nullptr;
 static cvar_t *enabled = nullptr, *live = nullptr, *completed = nullptr;
 static float retryAt = 0;
 const float now = gpGlobals->time;
 if (!owner) {
  if (retryAt > now && retryAt - now <= 1.0f) return false;
  owner = CVAR_GET_POINTER("competitive_bot_away_userid");
  retryAt = now + 1.0f;
 }
 if (!owner || owner->value <= 0) return false;
 const int userid = GETPLAYERUSERID(bot->edict());
 if (owner->value != static_cast<float>(userid)) return false;
 if (!until) until = CVAR_GET_POINTER("competitive_bot_away_until");
 if (!mode) mode = CVAR_GET_POINTER("competitive_game_mode");
 if (!enabled) enabled = CVAR_GET_POINTER("competitive_bot_away");
 if (!live) live = CVAR_GET_POINTER("competitive_match_live");
 if (!completed) completed = CVAR_GET_POINTER("competitive_match_completed");
 return until && mode && enabled && live && completed && simulatedAwayLease(now,
    until->value, owner->value, userid, mode->value, enabled->value > 0,
    live->value > 0, completed->value > 0);
}

bool Pause(CCSBot *bot)
{
 if (!Completed() && !SimulatedAway(bot)) return false;
 bot->ResetStuckMonitor();
 bot->pev->button = bot->pev->oldbuttons = 0;
 bot->pev->impulse = 0;
	CancelGrenade(bot);
	bot->StopRapidFire(); bot->ClearMovement();
	return true;
}

bool MobileCombatWeapon(CCSBot *bot)
{
 if(!Enabled() || !combatMovement.value || !bot || !bot->IsAlive() || Completed()
    || bot->IsOnLadder() || !(bot->pev->flags & FL_ONGROUND) || bot->IsBlind()
    || bot->IsReloading() || bot->IsDefusingBomb() || bot->IsEscapingFromBomb()
    || bot->m_bIsVIP || bot->GetTask()==CCSBot::PLANT_BOMB
    || bot->GetTask()==CCSBot::HOLD_POSITION || bot->GetTask()==CCSBot::SNIPING) return false;
 auto *enemy=bot->GetEnemy();auto *weapon=bot->GetActiveWeapon();
 if(!enemy || !weapon || !TargetAllowed(enemy) || !bot->IsEnemyVisible() || !bot->IsVisible(enemy,true)) return false;
 int id=weapon->m_iId;
 bool smg=id==WEAPON_MP5N || id==WEAPON_TMP || id==WEAPON_P90 || id==WEAPON_MAC10 || id==WEAPON_UMP45;
 bool shotgun=id==WEAPON_M3 || id==WEAPON_XM1014;
 float range=(enemy->pev->origin-bot->pev->origin).Length2D();
 return (smg && range>=120 && range<=900) || (shotgun && range>=100 && range<=450);
}

void BeginCombatMovement(CCSBot *bot)
{
 runGunWindows[bot->entindex()]=CompetitiveBotPolicy::RunGunWindow {};
 mobilityDecided[bot->entindex()]=mobilityPreferred[bot->entindex()]=false;
 coverPeeks[bot->entindex()]=CoverPeek {};
}
bool PreferMobileCombat(CCSBot *bot)
{
 // Attack entry can precede visual recognition. Decide once the engagement is visible.
 if(!MobileCombatWeapon(bot)) return false;
 const int slot=bot->entindex();
 if(!mobilityDecided[slot]) {
  mobilityDecided[slot]=true;
  mobilityPreferred[slot]=RANDOM_FLOAT(0,100)<75;
 }
 return mobilityPreferred[slot];
}

bool SafeCombatStrafe(CCSBot *bot,bool left)
{
 if(!Enabled() || !combatMovement.value) return true; // Preserve stock behavior when opted out.
 if(!bot->IsAlive() || Completed() || bot->IsOnLadder() || !(bot->pev->flags & FL_ONGROUND)
    || bot->pev->waterlevel>1 || !bot->IsEnemyVisible()) return false;
 // Probe a short sideways corridor using the player's hull, then check the floor.
 float yaw=(bot->pev->v_angle.y+(left?90.0f:-90.0f))*float(M_PI/180.0);
 Vector side(std::cos(yaw),std::sin(yaw),0);
 Vector next=bot->pev->origin+side*72;
 TraceResult tr;
 UTIL_TraceHull(bot->pev->origin,next,dont_ignore_monsters,
                bot->IsCrouching()?head_hull:human_hull,bot->edict(),&tr);
 if(!CompetitiveBotPolicy::ClearTrace(tr.flFraction,tr.fStartSolid,tr.fAllSolid)) return false;
 UTIL_TraceLine(next,next-Vector(0,0,72),ignore_monsters,bot->edict(),&tr);
 return !tr.fStartSolid && !tr.fAllSolid && tr.flFraction<1 && tr.vecPlaneNormal.z>=.7f;
}

bool RifleBuying()
{
 return Enabled() && rifleBuy.value && TheCSBots()->AllowRifles();
}
void BeginCompetitiveBuy(CCSBot *bot)
{
 buyRoles[bot->entindex()]=CompetitiveBotPolicy::CompetitiveBuyRole(RANDOM_LONG(0,99));
}
int BuyPreference(CCSBot *bot,int index)
{
 const bool ct=bot->m_iTeam==CT;
 const int rifle=ct?WEAPON_M4A1:WEAPON_AK47;
 if(index==0) {
  int role=buyRoles[bot->entindex()];
  if(role==1 && TheCSBots()->AllowSnipers()) return WEAPON_AWP;
  if(role==2 && TheCSBots()->AllowShotguns()) return WEAPON_M3;
  return rifle;
 }
 if(index==1) return rifle;
 if(index==2) return ct?WEAPON_FAMAS:WEAPON_GALIL;
 return WEAPON_MP5N;
}

namespace {
// Check the whole short route, including support between endpoints, not just the destination.
bool PeekRoute(CCSBot *bot,const Vector &from,const Vector &to)
{
 TraceResult tr;
 UTIL_TraceHull(from,to,dont_ignore_monsters,human_hull,bot->edict(),&tr);
 if(!CompetitiveBotPolicy::ClearTrace(tr.flFraction,tr.fStartSolid,tr.fAllSolid)) return false;
 int steps=int((to-from).Length2D()/16)+1;
 for(int i=0;i<=steps;++i) {
  Vector point=from+(to-from)*(float(i)/steps);
  UTIL_TraceLine(point,point-Vector(0,0,54),ignore_monsters,bot->edict(),&tr);
  if(tr.fStartSolid || tr.fAllSolid || tr.flFraction==1 || tr.vecPlaneNormal.z<0.7f) return false;
 }
 return true;
}
bool PeekCovered(CCSBot *bot,const Vector &origin,const Vector &enemyEye)
{
 // Head, torso and both shoulders must be occluded by nearby solid cover.
 Vector facing=enemyEye-origin; facing.z=0; facing.NormalizeInPlace();
 Vector side(-facing.y,facing.x,0);
 const Vector points[]={origin+Vector(0,0,28), origin,
  origin+Vector(0,0,18)+side*16, origin+Vector(0,0,18)-side*16};
 for(const auto &point:points) {
  TraceResult tr;
  UTIL_TraceLine(point,enemyEye,ignore_monsters,ignore_glass,bot->edict(),&tr);
  if(tr.fStartSolid || tr.fAllSolid || tr.flFraction==1 || (tr.vecEndPos-point).Length()>128) return false;
 }
 return true;
}
bool PeekMove(CCSBot *bot,const Vector &goal)
{
 Vector delta=goal-bot->pev->origin; delta.z=0; delta.NormalizeInPlace();
 float yaw=bot->pev->v_angle.y*float(M_PI/180.0);
 float forward=delta.x*std::cos(yaw)+delta.y*std::sin(yaw);
 float left=-delta.x*std::sin(yaw)+delta.y*std::cos(yaw);
 // Movement keys quantize the direction: test that actual corridor as well as
 // the straight route to the goal, including room to brake before a wall.
 int f=forward>.25f?1:forward<-.25f?-1:0;
 int l=left>.25f?1:left<-.25f?-1:0;
 Vector command(f*std::cos(yaw)-l*std::sin(yaw),
                f*std::sin(yaw)+l*std::cos(yaw),0);
 command.NormalizeInPlace();
 float speed=bot->pev->maxspeed*(bot->IsRunning()?1.0f:.4f);
 float distance=std::max(24.0f,speed*(g_flBotFullThinkInterval+.1f));
 if(!PeekRoute(bot,bot->pev->origin,bot->pev->origin+command*distance)) return false;
 if(f>0) bot->MoveForward(); else if(f<0) bot->MoveBackward();
 if(l>0) bot->StrafeLeft(); else if(l<0) bot->StrafeRight();
 return true;
}
bool NextStrafe(CCSBot *bot, CoverPeek &peek, bool reverse=false)
{
 Vector origin=bot->pev->origin;
 if(bot->IsCrouching()) origin.z+=18;
 Vector toward=peek.enemyEye-origin; toward.z=0; toward.NormalizeInPlace();
 Vector side(-toward.y,toward.x,0);
 int first=RANDOM_LONG(0,1)?1:-1;
 if(reverse) first=DotProduct(peek.covered-origin,side)>0?-1:1;
 float distance=RANDOM_FLOAT(40,96);
 for(float step:{distance,32.0f}) for(int sign:{first,-first}) {
  Vector candidate=origin+side*(sign*step);
  if(PeekRoute(bot,origin,candidate)) {
   peek.covered=candidate;
   return true;
  }
 }
 return false;
}

}
bool RunAndGun(CCSBot *bot)
{
 const float mode=CVAR_GET_FLOAT("competitive_game_mode");
 if(!Enabled() || !combatMovement.value || (mode!=1 && mode!=2) || !bot || !bot->IsAlive() || Completed()
  || CSGameRules()->IsFreezePeriod() || bot->IsBlind() || bot->IsReloading() || bot->IsOnLadder()
  || !(bot->pev->flags&FL_ONGROUND) || bot->pev->waterlevel>1 || bot->HasShield()
  || bot->IsDefusingBomb() || bot->IsEscapingFromBomb() || bot->m_bIsVIP
  || bot->GetTask()==CCSBot::PLANT_BOMB || bot->GetTask()==CCSBot::HOLD_POSITION
  || bot->GetTask()==CCSBot::SNIPING || IsManagingGrenade(bot) || HasHumanOrder(bot))return false;
 auto *enemy=bot->GetEnemy();auto *weapon=bot->GetActiveWeapon();
 if(!enemy || !enemy->IsAlive() || !weapon || !TargetAllowed(enemy)
  || !bot->IsEnemyVisible() || !bot->IsVisible(enemy,true))return false;
 const int id=weapon->m_iId;
 const bool smg=id==WEAPON_MP5N || id==WEAPON_TMP || id==WEAPON_P90 || id==WEAPON_MAC10 || id==WEAPON_UMP45;
 const bool shotgun=id==WEAPON_M3 || id==WEAPON_XM1014;
 const bool rifle=id==WEAPON_AK47 || id==WEAPON_M4A1 || id==WEAPON_FAMAS || id==WEAPON_GALIL || id==WEAPON_AUG || id==WEAPON_SG552;
 Vector toward=enemy->pev->origin-bot->pev->origin;toward.z=0;
 const float range=toward.NormalizeInPlace();
 const int chance=CompetitiveBotPolicy::RunGunChance(smg,shotgun,rifle,bot->IsUsingPistol(),range);
 if(!chance)return false;
 auto &window=runGunWindows[bot->entindex()];
 if(!window.decided)window.Decide(gpGlobals->time,chance,RANDOM_LONG(0,99),RANDOM_LONG(0,1)?1:-1);
 if(!window.Active(gpGlobals->time))return false;
 const Vector side(-toward.y,toward.x,0);
 const float close=shotgun?120.0f:smg?180.0f:260.0f;
 Vector origin=bot->pev->origin;if(bot->IsCrouching())origin.z+=18;
 const float step=std::max(48.0f,bot->pev->maxspeed*(g_flBotFullThinkInterval+.1f));
 for(int attempt=0;attempt<2;++attempt) {
  Vector direction=side*float(window.side)+(range>close?toward*1.5f:Vector(0,0,0));
  direction.NormalizeInPlace();const Vector goal=origin+direction*step;
  if(PeekRoute(bot,origin,goal)) {
   bot->StandUp();bot->Run();bot->ClearMovement();
   if(PeekMove(bot,goal)){coverPeeks[bot->entindex()].cycle.phase=CompetitiveBotPolicy::PeekPhase::Idle;return true;}
  }
  window.side=-window.side;
 }
 return false;
}

bool ApproachWithPistol(CCSBot *bot)
{
 if(!Enabled() || !combatMovement.value || !bot || !bot->IsAlive() || Completed()
  || !bot->IsUsingPistol() || bot->IsBlind() || bot->IsReloading()
  || bot->IsOnLadder() || !(bot->pev->flags&FL_ONGROUND) || bot->pev->waterlevel>1
  || bot->IsDefusingBomb() || bot->IsEscapingFromBomb() || bot->m_bIsVIP
  || bot->HasShield() || bot->GetTask()==CCSBot::PLANT_BOMB
  || bot->GetTask()==CCSBot::HOLD_POSITION || bot->GetTask()==CCSBot::SNIPING
  || IsManagingGrenade(bot) || HasHumanOrder(bot)) return false;
 auto *enemy=bot->GetEnemy();
 if(!enemy || !enemy->IsAlive() || !TargetAllowed(enemy)
  || !bot->IsEnemyVisible() || !bot->IsVisible(enemy,true)) return false;
 Vector toward=enemy->pev->origin-bot->pev->origin; toward.z=0;
 // Close to a useful pistol distance, rather than charging into point-blank range.
 if(toward.Length2D()<=400) return false;
 toward.NormalizeInPlace();
 Vector origin=bot->pev->origin;
 if(bot->IsCrouching()) origin.z+=18;
 const float step=std::max(48.0f,bot->pev->maxspeed*(g_flBotFullThinkInterval+.1f));
 // Check the standing corridor and its floor before abandoning a crouched hold.
 if(!PeekRoute(bot,origin,origin+toward*step)) return false;
 bot->StandUp();
 bot->Run();
 bot->ClearMovement();
 // Also validates the actual, view-relative movement keys before issuing them.
 return PeekMove(bot,bot->pev->origin+toward*step);
}

bool UpdateCoverPeek(CCSBot *bot)
{
 using CompetitiveBotPolicy::PeekPhase;
 auto &peek=coverPeeks[bot->entindex()];
 auto *enemy=bot->GetEnemy(); auto *weapon=bot->GetActiveWeapon();
 const float now=gpGlobals->time;
 bool rifle=weapon && (weapon->m_iId==WEAPON_AK47 || weapon->m_iId==WEAPON_M4A1
  || weapon->m_iId==WEAPON_FAMAS || weapon->m_iId==WEAPON_GALIL
  || weapon->m_iId==WEAPON_AUG || weapon->m_iId==WEAPON_SG552);
 if(!Enabled() || !coverPeek.value || Completed() || !bot->IsAlive() || !rifle
  || !enemy || !TargetAllowed(enemy) || !enemy->IsAlive() || bot->IsBlind()
  || bot->IsReloading() || bot->IsOnLadder() || !(bot->pev->flags&FL_ONGROUND)
  || bot->pev->waterlevel>1 || bot->IsDefusingBomb() || bot->IsEscapingFromBomb()
  || bot->m_bIsVIP || bot->HasShield() || bot->GetTask()==CCSBot::PLANT_BOMB
  || bot->GetTask()==CCSBot::HOLD_POSITION || bot->GetTask()==CCSBot::SNIPING
  || IsManagingGrenade(bot) || HasHumanOrder(bot)) {
  peek.cycle.phase=PeekPhase::Idle; return false;
 }
 const int enemyId=GETPLAYERUSERID(enemy->edict());
 if(peek.cycle.phase!=PeekPhase::Idle && (peek.enemyId!=enemyId || now>=peek.expires)) {
  peek.cycle.phase=PeekPhase::Idle; peek.nextProbe=now+1; return false;
 }
 if(peek.cycle.phase==PeekPhase::Idle) {
  if(now<peek.nextProbe || !bot->IsEnemyVisible() || !bot->IsVisible(enemy,true)) return false;
  peek.nextProbe=now+RANDOM_FLOAT(1,2);
  int participants=0;
  for(int i=1;i<=gpGlobals->maxClients;++i) {
   auto *other=Player(i);
   if(other && other->IsBot() && other!=bot && other->IsAlive() && other->m_iTeam==bot->m_iTeam
      && coverPeeks[i].cycle.phase!=PeekPhase::Idle && now<coverPeeks[i].expires) ++participants;
  }
  if(!CompetitiveBotPolicy::PeekParticipation(participants)) return false;
  Vector toward=enemy->pev->origin-bot->pev->origin; toward.z=0;
  float range=toward.Length();
  if(range<200 || range>1800) return false;
  toward.NormalizeInPlace(); Vector side(-toward.y,toward.x,0);
  Vector origin=bot->pev->origin;
  // Probe with a standing hull even if stock combat chose to crouch.
  if(bot->IsCrouching()) origin.z+=18;
  bool found=false;
  int first=RANDOM_LONG(0,1)?1:-1;
  for(int distance=40;distance<=88 && !found;distance+=24) {
   for(int sign:{first,-first}) {
    Vector candidate=origin+side*float(sign*distance);
    if(PeekRoute(bot,origin,candidate) && PeekCovered(bot,candidate,enemy->EyePosition())) {
     peek.covered=candidate; found=true; break;
    }
   }
  }
  peek.hasCover=found;
  if(!found) {
   if(!combatMovement.value) return false;
   // Open-space tap/strafe uses the same safe movement and recovery gates,
   // but is not presented as a cover peek.
   for(int sign:{first,-first}) {
    Vector candidate=origin+side*float(sign*48);
    if(PeekRoute(bot,origin,candidate)) { peek.covered=candidate; found=true; break; }
   }
   if(!found) return false;
  }
  peek.exposed=origin; peek.enemyEye=enemy->EyePosition(); peek.enemyId=enemyId;
  peek.expires=now+12; peek.shotClip=-1; peek.detours=0; peek.progress.Reset();
  peek.cycle.phase=PeekPhase::Fire; peek.cycle.deadline=now+1.5f;
  peek.volleySize=CompetitiveBotPolicy::RifleVolleySize(range,RANDOM_LONG(0,99));
 }
 // Never track an unseen target through the wall. Keep the last observed sightline.
 if(bot->IsEnemyVisible() && bot->IsVisible(enemy,true)) peek.enemyEye=enemy->EyePosition();
 if(peek.cycle.phase==PeekPhase::Fire && peek.shotClip>=0
    && (CompetitiveBotPolicy::RifleVolleyComplete(peek.shotClip,weapon->m_iClip,peek.volleySize)
        || now>=peek.volleyUntil || !bot->IsEnemyVisible())) {
  peek.cycle.Start(now); peek.shotClip=-1;
 }
 bool covered=!peek.hasCover || PeekCovered(bot,bot->pev->origin,peek.enemyEye);
 Vector goal=peek.cycle.phase==PeekPhase::Expose && peek.hasCover?peek.exposed:peek.covered;
 bool arrived=(goal-bot->pev->origin).Length2D()<10;
 auto previous=peek.cycle.phase;
 if(!peek.cycle.Step(now,arrived,covered,RANDOM_FLOAT(.22f,.38f))) {
  peek.nextProbe=now+2; bot->ClearMovement(); bot->ClearPrimaryAttack(); return true;
 }
 if(peek.cycle.phase!=PeekPhase::Fire) peek.shotClip=-1;
 if(previous!=peek.cycle.phase) peek.progress.Reset();
 if(previous!=PeekPhase::Fire && peek.cycle.phase==PeekPhase::Fire) {
  peek.expires=now+12; peek.detours=0;
  peek.volleySize=CompetitiveBotPolicy::RifleVolleySize(
   (peek.enemyEye-bot->pev->origin).Length(),RANDOM_LONG(0,99));
  // No fixed A/D alternation: repeated steps in either direction are possible.
  if(!peek.hasCover && !NextStrafe(bot,peek)) {
   peek.cycle.phase=PeekPhase::Idle; peek.nextProbe=now+.3f; return false;
  }
 }
 bot->StandUp(); bot->Run(); bot->ClearMovement();
 bot->ClearPrimaryAttack();
 if(peek.cycle.phase==PeekPhase::Retreat || peek.cycle.phase==PeekPhase::Expose) {
  goal=peek.cycle.phase==PeekPhase::Retreat || !peek.hasCover?peek.covered:peek.exposed;
  float distance=(goal-bot->pev->origin).Length2D();
  if(distance<24) bot->Walk();
  if(peek.progress.Stalled(now,distance) || !PeekRoute(bot,bot->pev->origin,goal)
     || !PeekMove(bot,goal)) {
   peek.progress.Reset();
   // Try the opposite safe side once. A failed return to cover becomes ordinary
   // repositioning; never pretend the replacement endpoint provides cover.
   if(combatMovement.value && peek.detours++==0 && NextStrafe(bot,peek,true)) {
    peek.hasCover=false; peek.cycle.Start(now); return true;
   }
   // Do not fall through to stock dodge input on the same blocked tick.
   peek.cycle.phase=PeekPhase::Idle; peek.nextProbe=now+2; return true;
  }
 } else if(peek.cycle.phase==PeekPhase::Fire && bot->IsEnemyVisible()
           && bot->pev->velocity.Length2D()<10
           && ((peek.shotClip>=0 && now<peek.volleyUntil)
             || CompetitiveBotPolicy::RifleTapReady(bot->pev->velocity.Length2D(),
              bot->pev->punchangle.Length2D(),weapon->m_iShotsFired,true))) {
  // FAMAS burst mode would emit three shots from a single trigger press.
  if(weapon->m_iId==WEAPON_FAMAS && (weapon->m_iWeaponState & WPNSTATE_FAMAS_BURST_MODE)) {
   bot->SecondaryAttack(); return true;
  }
  bot->FireWeaponAtEnemy();
 }
 return true;
}

bool RememberEnemy(CCSBot *bot)
{
 return Enabled() && bot->GetEnemy() && TargetAllowed(bot->GetEnemy())
  && CompetitiveBotPolicy::RememberThreat(bot->GetTimeSinceLastSawEnemy());
}
bool HoldLastEnemyAngle(CCSBot *bot)
{
 if(!RememberEnemy(bot) || bot->IsEnemyVisible() || bot->IsBlind()
    || !CompetitiveBotPolicy::HoldLostAngle(bot->GetTimeSinceLastSawEnemy())
    || bot->GetDisposition()==CCSBot::IGNORE_ENEMIES || bot->IsDefusingBomb()
    || bot->IsEscapingFromBomb() || bot->IsOnLadder() || bot->IsReloading()
    || bot->GetTask()==CCSBot::PLANT_BOMB || HasHumanOrder(bot)) return false;
 // A newly visible attacker takes precedence over the old corner.
 if(bot->GetTimeSinceAttacked()<1 && bot->GetAttacker() && bot->GetAttacker()!=bot->GetEnemy()
    && bot->IsVisible(bot->GetAttacker(),true)) return false;
 bot->ClearMovement(); bot->ClearPrimaryAttack(); bot->AimAtEnemy();
 return true;
}

void RifleTapRequested(CCSBot *bot)
{
 auto &peek=coverPeeks[bot->entindex()]; auto *weapon=bot->GetActiveWeapon();
 if(peek.cycle.phase==CompetitiveBotPolicy::PeekPhase::Fire && weapon && peek.shotClip<0) {
  peek.shotClip=weapon->m_iClip;
  peek.volleyUntil=gpGlobals->time+.65f;
 }
}

void ReleaseRifleTap(CCSBot *bot)
{
 auto &peek=coverPeeks[bot->entindex()]; auto *weapon=bot->GetActiveWeapon();
 // Upkeep runs faster than combat decisions: cap the actual volley, not trigger requests.
 if(peek.cycle.phase!=CompetitiveBotPolicy::PeekPhase::Idle && peek.shotClip>=0
    && weapon && (CompetitiveBotPolicy::RifleVolleyComplete(peek.shotClip,weapon->m_iClip,peek.volleySize)
      || gpGlobals->time>=peek.volleyUntil || !bot->IsEnemyVisible())) {
  bot->StopRapidFire(); bot->ClearPrimaryAttack();
 }
}

bool TypingInterrupted(CCSBot *bot)
{
 const bool carryingSnowball = bot->IsUsingHEGrenade() && CVAR_GET_FLOAT("sw_toggle")==1
     && !bot->IsThrowingGrenade() && bot->pev->maxspeed>=200.0f;
 return bot->IsAlive() && (IsManagingGrenade(bot)
     || bot->IsOnLadder() || !(bot->pev->flags & FL_ONGROUND) || (bot->IsUsingGrenade() && !carryingSnowball) || bot->IsBusy() || bot->IsBlind() || bot->IsEscapingFromBomb()
     || bot->IsCarryingBomb() || bot->m_bIsVIP || bot->IsEnemyVisible()
     || bot->GetTimeSinceAttacked() < 2 || (!carryingSnowball && (bot->pev->button & IN_ATTACK))
     || bot->GetRecognizedEnemy());
}

bool PauseForTyping(CCSBot *bot)
{
 if (!Enabled() || !bot || !bot->IsAlive() || Completed()) return false;
 auto &reply = State(bot).reply;
 if (!reply.active || gpGlobals->time < reply.typingStart || gpGlobals->time >= reply.due || TypingInterrupted(bot)) return false;
 auto *human = Player(reply.listenerSlot);
 if (!CompetitiveBotPolicy::DeliveryCurrent(gpGlobals->time, reply.issued, reply.deadline,
    reply.round, roundSerial, reply.speaker, Identity(bot), reply.listener, Identity(human))) return false;
 bot->ResetStuckMonitor();
 bot->ClearMovement();
 return true;
}

void Reset(bool preserveRaceNavigation)
{
 for(auto &peek:coverPeeks) peek=CoverPeek {};
	LoadCallouts();
 casualBanter = CasualBanterSchedule {};
 pingComplaintNext=0;for(auto &time:nextSpreeChat)time=0;for(auto &team:placeNext)for(auto &time:team)time=0;
 for(auto &time:lastHumanChat)time=-100;
	ResetGrenades(true);
	ResetCaptains();
 captainRoundStarted=-1;for(auto &gate:openingPlans)gate=OpeningPlanGate {};
 ResetTraffic(preserveRaceNavigation);
 ResetTactics(true);
 for(auto &gate:tacticalGate)gate=TacticalCommsGate {};
 for(auto &time:humanCaptainUntil)time=0;
 for(auto &watch:watches)watch=WatchOrder {};
	for (auto &state : slots) state = Slot {};
	for (auto &save : eco) save = false;
	for (auto &time : nextTeamChat) time = 0;
	for (auto &time : nextTeamPing) time = 0;
	for (auto &time : nextComplaint) time = 0;
	lifecycle = CompetitiveBotPolicy::Lifecycle {}; nextFrame = 0;
	matchId[0] = 0; aiBusyUntil = 0; ++roundSerial;
}

void RoundRestart()
{
 for(auto &peek:coverPeeks) peek=CoverPeek {};
	ResetGrenades();
	ResetCaptains();
 captainRoundStarted=-1;for(auto &gate:openingPlans)gate=OpeningPlanGate {};
 ResetTraffic();
 ResetTactics(false);
 for(auto &time:humanCaptainUntil)time=0;
 for(auto &time:lastHumanChat)time=-100;
 for(auto &watch:watches)watch=WatchOrder {};
	++roundSerial;
	for (auto &state : slots) { state.reply.active = false; state.nextOrder = 0; state.nextPing = 0; }
	for (auto &time : nextTeamPing) time = 0;
 for(auto &time:nextSpreeChat)time=0;
	for (auto &save : eco) save = false;
}

void Frame()
{
 RefreshLatency();
#ifndef _WIN32
 // Dedicated companion receives a copied snapshot; no engine calls on network threads.
 using Publish = void (*)(int, const BotQuery::Bot *, size_t);
 static Publish publish = reinterpret_cast<Publish>(dlsym(RTLD_DEFAULT, "regamedll_query_snapshot_v1"));
 static bool warned = false;
 static float nextQuery = 0;
 static int ids[MAX_CLIENTS + 1] = {};
 static float joined[MAX_CLIENTS + 1] = {};
 if (queryHook.value > 0 && IS_DEDICATED_SERVER() && !publish && !warned) {
  ALERT(at_console, "bot_enable_query_hook needs libregamedll_query.so preloaded by the dedicated launcher.\n");
  warned = true;
 }
 if (publish && (gpGlobals->time >= nextQuery || nextQuery - gpGlobals->time > 1.0f)) {
  nextQuery = gpGlobals->time + 0.1f;
  BotQuery::Bot list[MAX_CLIENTS] = {}; size_t count = 0;
  for (int i = 1; i <= gpGlobals->maxClients && i <= MAX_CLIENTS; ++i) {
   auto *p = Player(i);
   if (!p || !p->IsBot()) { ids[i] = 0; continue; }
   int id = GETPLAYERUSERID(p->edict());
   if (ids[i] != id || joined[i] > gpGlobals->time) { ids[i] = id; joined[i] = gpGlobals->time; }
   Q_strlcpy(list[count].name, STRING(p->pev->netname));
   list[count++].seconds = gpGlobals->time - joined[i];
  }
  publish(queryHook.value > 0 && IS_DEDICATED_SERVER(), list, count);
 }
#endif
 if(!BhopTraining::NoNavigation() && TheNavAreaList.empty() && !TheCSBots()->IsLearningMap())for(int i=1;i<=gpGlobals->maxClients;++i){auto *p=Player(i);if(p && p->IsBot() && p->IsAlive()){TryNavigationLearning(static_cast<CCSBot *>(p));break;}}
	if (!Enabled()) { Reset(true); return; }
	if (gpGlobals->time < nextFrame && nextFrame - gpGlobals->time < 1.0f) return;
	nextFrame = gpGlobals->time + 0.1f;
	PollAi();
	const char *id = CVAR_GET_STRING("competitive_match_id");
	if (Q_strcmp(id, matchId)) { Reset(); Q_strlcpy(matchId, id); }
	auto change = lifecycle.Observe(Flag("competitive_match_completed"),
		Flag("competitive_match_live") && !CSGameRules()->IsFreezePeriod(),
		int(CVAR_GET_FLOAT("competitive_bot_buy_epoch")));
	if (change.ended) {
		++roundSerial;
		for (auto &state : slots) { state.reply.active = false; state.nextChat = 0; }
		if (roundChat.value) { TeamLine(TERRORIST, "gg"); TeamLine(CT, "gg"); }
	}
	MaintainBombRecovery();
	MaintainSiteCamping();
	MaintainCaptains();
	if (change.greet) {
		if (roundChat.value) { TeamLine(TERRORIST, "glhf"); TeamLine(CT, "glhf"); }
	}
 MaintainCasualBanter();
 UpdateSpreeReactions();
	for (int i = 1; i <= gpGlobals->maxClients; ++i) {
		auto *p = Player(i);
		if (!p || !p->IsBot()) continue;
		auto *bot = static_cast<CCSBot *>(p);
  if (SimulatedAway(bot)) { State(bot).reply.active = false; continue; }
  auto &watch=watches[i];
  if(!bot->IsFetchingBomb() && !IsRotatingSites(bot) && watch.id==GETPLAYERUSERID(bot->edict()) && watch.expires>gpGlobals->time && bot->IsAlive() && !bot->IsEnemyVisible() && (watch.goal-bot->pev->origin).LengthSquared()<150*150) {
   bot->TryToHide(bot->GetLastKnownArea(),watch.expires-gpGlobals->time,150,true,true);watch.expires=0;
  }
  UpdateTactics(bot);
		ReportEnemyPing(bot);
		if (change.rebuy && bot->IsAlive()) bot->RestartCompetitiveBuying();
		auto &reply = State(bot).reply;
		if (IsSilentSubstitute(bot)) { reply.active = false; continue; }
		if (!reply.active) continue;
		const float elapsed = gpGlobals->time - reply.lastTypingCheck;
		if (elapsed > 0) reply.lastTypingCheck = gpGlobals->time;
		if (elapsed > 0 && !Completed() && TypingInterrupted(bot)) {
			reply.due += elapsed;
			if (gpGlobals->time > reply.deadline) reply.active = false;
			continue;
		}
		if (gpGlobals->time < reply.due) continue;
		auto *human = Player(reply.listenerSlot);
		if (!CompetitiveBotPolicy::DeliveryCurrent(gpGlobals->time, reply.issued, reply.deadline,
			reply.round, roundSerial, reply.speaker, Identity(bot), reply.listener, Identity(human))
			|| (human && !CanHear(bot, human, reply.teamOnly)) || (reply.teamOnly && Ffa())
			|| (reply.subjectSlot && !CompetitiveBotPolicy::SameRecipient(reply.subject, Identity(Player(reply.subjectSlot))))
            || (reply.planAnnouncement && (!bot->IsAlive() || !openingPlans[bot->m_iTeam].deliver(gpGlobals->time-captainRoundStarted)
                || reply.planRevision!=plans[bot->m_iTeam].revision || plans[bot->m_iTeam].leaderId!=GETPLAYERUSERID(bot->edict())))
            || (reply.exchange>=0 && (Completed() || !roundChat.value || !textChat.value || !CanExchange(bot)))
            || (reply.aceReply && !IsRoundAce(Player(reply.subjectSlot)))
            || (reply.captainReply && !RoundTacticsAllowed())
            || (reply.tactical && Completed())) { reply.active = false; continue; }
		if (reply.tactical && (bot->IsAttacking() || bot->GetTimeSinceAttacked() < 2.0f
			|| (bot->pev->button & IN_ATTACK) || (human && (human->pev->button & IN_ATTACK)))) continue;
		// Use the normal game chat delivery path, including mute/dead/team rules and hooks.
		const char *format = reply.teamOnly ? (bot->IsAlive() ? "#Cstrike_Chat_T" : "#Cstrike_Chat_T_Dead")
			: (bot->IsAlive() ? "#Cstrike_Chat_All" : "#Cstrike_Chat_AllDead");
		reply.active = false;
		SendSayMessage(bot, reply.teamOnly ? "say_team" : "say", reply.teamOnly,
			reply.text, format, nullptr, !bot->IsAlive(), nullptr, false);
  if (reply.exchange>=0) ContinueExchange(bot,reply);
  const bool asked = strchr(reply.text, '?') != nullptr;
  if (reply.conversational || asked || reply.exchange>=0) {
   for (int i=1; i<=gpGlobals->maxClients; ++i) {
    auto *listener=Player(i);
    if (!listener || (human && listener!=human) || !CanHear(bot,listener,reply.teamOnly)) continue;
    auto &state=State(listener);
    state.partner={bot->entindex(), Identity(bot), Identity(listener), roundSerial, reply.teamOnly, gpGlobals->time+(asked ? 120.0f : 20.0f)};
    Q_strlcpy(state.question, (asked || reply.exchange>=0) ? reply.text : "");
   }
  }
  // Independent typing delays must not let an acknowledgement overtake its order.
  if(reply.planAnnouncement && bot->IsAlive() && plans[bot->m_iTeam].active
     && plans[bot->m_iTeam].leaderId==GETPLAYERUSERID(bot->edict())) {
   char captainName[64],ack[91];CleanName(bot,captainName);
   Q_snprintf(ack,sizeof(ack),"roger, %s",captainName);
   for(int slot=1;slot<=gpGlobals->maxClients;++slot) {
    auto *member=Player(slot);
    if(!member || member==bot || !member->IsBot() || !member->IsAlive() || member->m_iTeam!=bot->m_iTeam)continue;
    auto *teammate=static_cast<CCSBot *>(member);
    if(!InitiatesChat(teammate) || !Queue(teammate,nullptr,true,ack,true))continue;
    State(teammate).reply.captainReply=true;
    State(teammate).reply.subjectSlot=bot->entindex();State(teammate).reply.subject=Identity(bot);
    break;
   }
  }
	}
}

void Chat(CBasePlayer *speaker, bool teamOnly, const char *text)
{
	if (!Enabled() || !speaker || speaker->IsBot() || !CombatTeam(speaker)
		|| (speaker->pev->flags & (FL_FAKECLIENT | FL_PROXY))) return;
	char phrase[97]; bool question = false;
	if (!normalizeTeamPhrase(text, phrase, question)) return;
	casualBanter.lastHuman=gpGlobals->time;
 lastHumanChat[speaker->m_iTeam]=gpGlobals->time;
 if (HumanCaptainCall(speaker,text)) return;
	auto &humanState = State(speaker);
 bool tagalog=Word(phrase,"ka") || Word(phrase,"ikaw") || Word(phrase,"ba") || Word(phrase,"ano");
 if(!Q_strcmp(phrase,"sorry") || !Q_strcmp(phrase,"sry") || !Q_strcmp(phrase,"my bad")) {
  for(int i=1;i<=gpGlobals->maxClients;++i){auto *p=Player(i);if(!p || !p->IsBot() || !p->IsAlive())continue;auto *b=static_cast<CCSBot *>(p);auto &hurt=State(b);
   if(hurt.hurtActor!=speaker->entindex() || hurt.hurtId!=GETPLAYERUSERID(speaker->edict()) || gpGlobals->time-hurt.hurtAt>20 || p->m_iTeam!=speaker->m_iTeam)continue;
   float next=hurt.nextChat;hurt.nextChat=0;if(Queue(b,speaker,true,"all good, just watch your fire")){hurt.hurtAt=-100;return;}hurt.nextChat=next;
  }
 }

	if (gpGlobals->time < humanState.nextOrder) return;
 TeamOrder order=parseTeamOrder(text);
 if(order==TeamOrder::None)for(int i=0;i<aliasCount;++i)if(!Q_strcmp(phrase,aliases[i].from)){order=parseTeamOrder(aliases[i].to);break;}
 if(!CompetitiveBotPolicy::EconomyAllowed(Ffa(),CVAR_GET_FLOAT("competitive_game_mode"))
   && (order==TeamOrder::Eco || order==TeamOrder::Force || order==TeamOrder::FullBuy || order==TeamOrder::HalfBuy || order==TeamOrder::Save))return;
	if (teamOrders.value && RoundTacticsAllowed() && order != TeamOrder::None
		&& CompetitiveBotPolicy::ActionsAllowed(Enabled(), Completed(), Ffa(), teamOnly, speaker->IsAlive(), true)) {
		humanState.nextOrder = gpGlobals->time + 2.0f;
  humanCaptainUntil[speaker->m_iTeam]=gpGlobals->time+600;humanLeaderSlot[speaker->m_iTeam]=speaker->entindex();humanLeaderId[speaker->m_iTeam]=GETPLAYERUSERID(speaker->edict());plans[speaker->m_iTeam].active=false;
		CCSBot *ack = nullptr; bool applied = false;
		bool economy = order == TeamOrder::Eco || order == TeamOrder::Force || order == TeamOrder::FullBuy;
		bool alreadyBought=false;
		bool buyTime = !TheCSBots()->IsBombPlanted() && (CSGameRules()->IsFreezePeriod() || TheCSBots()->GetElapsedRoundTime() < 15.0f);
  if(order==TeamOrder::Save && buyTime){order=TeamOrder::Eco;economy=true;}
		if (economy && buyTime) {eco[speaker->m_iTeam] = order == TeamOrder::Eco;SetTeamEconomy(speaker->m_iTeam,order==TeamOrder::Eco);}
		for (int i = 1; i <= gpGlobals->maxClients; ++i) {
			auto *p = Player(i);
			if (!p || !p->IsBot() || !CanHear(p, speaker, true)) continue;
			auto *bot = static_cast<CCSBot *>(p);
			if (!ack) ack = bot;
			if (economy && buyTime && Eligible(bot, speaker)) {
				if(!bot->IsBuying() && bot->m_rgpPlayerItems[PRIMARY_WEAPON_SLOT])alreadyBought=true;
    else if (order != TeamOrder::Eco) bot->RestartCompetitiveBuying();
				applied = true;
			} else if (!economy && Apply(bot, speaker, order, text)) {
				applied = true; ack = bot;
				if (order == TeamOrder::Drop || order == TeamOrder::DropWeapon || order == TeamOrder::Jump) break;
			}
		}
		if (ack) Queue(ack, speaker, true, applied ? (alreadyBought?"i already bought, sorry":"roger") : "can't do that rn", true);
		return;
	}
	// Select a unique explicitly addressed bot; never substitute a different speaker.
	CCSBot *selected = nullptr; int matches = 0;
	for (int i = 1; i <= gpGlobals->maxClients; ++i) {
		auto *p = Player(i);
		if (!p || !p->IsBot() || !CanHear(p, speaker, teamOnly)) continue;
		char name[97]; bool unused;
		if (normalizeTeamPhrase(STRING(p->pev->netname), name, unused) && Word(phrase, name)) {
			selected = static_cast<CCSBot *>(p); ++matches;
		}
	}
	if(!selected) {
  for(int i=1;i<=gpGlobals->maxClients;++i){auto *p=Player(i);if(!p || !p->IsBot() || !CanHear(p,speaker,teamOnly))continue;
   char name[97];bool unused;if(!normalizeTeamPhrase(STRING(p->pev->netname),name,unused))continue;char *space=strchr(name,' ');if(space)*space=0;
   if(Q_strlen(name)>=3 && Word(phrase,name)){selected=static_cast<CCSBot *>(p);++matches;}
  }
 }
 if (matches > 1) return;
 bool identity=(Word(phrase,"bot") || Word(phrase,"bots") || Word(phrase,"human") || Word(phrase,"ai") || Word(phrase,"tao"))
  && (Word(phrase,"you") || Word(phrase,"ka") || Word(phrase,"ikaw")) && (question || Word(phrase,"are") || tagalog);
 bool answering=false;
 if (!selected || selected->entindex()==humanState.partner.slot) {
  auto *partner=Player(humanState.partner.slot);
  if (partner && partner->IsBot() && humanState.partner.Current(gpGlobals->time,roundSerial,teamOnly,Identity(partner),Identity(speaker))
      && CanHear(partner,speaker,teamOnly)) {
   selected=static_cast<CCSBot *>(partner);
   answering=humanState.question[0]!=0;
  }
 }
 bool greeting = Word(phrase,"hello") || Word(phrase,"hi") || Word(phrase,"hey") || Word(phrase,"yo");
 const bool room = !teamOnly && Ffa() && Flag("sw_toggle") && !Completed();
 // Prefer a participant in the audible exchange. A queued tactical or human
 // reply always keeps its slot. An explicit name always keeps its recipient.
 if (!matches && selected && (IsSilentSubstitute(selected) || SimulatedAway(selected)
     || (State(selected).reply.active && State(selected).reply.exchange<0))) {
  selected=nullptr;
  answering=false;
 }
 if (!selected && (room || identity || greeting || question || Word(phrase,"bot") || Word(phrase,"bots"))) {
  int priority=0, count=0;
  for (int i=1;i<=gpGlobals->maxClients;++i) {
   auto *p=Player(i);
   if (!p || !p->IsBot() || !CanHear(p,speaker,teamOnly)) continue;
   auto *b=static_cast<CCSBot *>(p);
   if (IsSilentSubstitute(b) || SimulatedAway(b)) continue;
   const auto &pending=State(b).reply;
   if (pending.active && !(room && pending.exchange>=0 && pending.exchangeTurn>0)) continue;
   const int rank=pending.active ? 2 : 1;
   if (rank<priority) continue;
   if (rank>priority) { priority=rank; count=0; }
   if (RANDOM_LONG(1,++count)==1) selected=b;
  }
 }
	const char *line = tagalog ? "nandito ako" : "i'm here";
 if (identity) line = tagalog ? "oo, bot ako" : "yes i'm a bot";
 else if (greeting) line = tagalog ? "uy, kamusta" : "hey";
 else if (answering) {
  line = tagalog ? "sige" : "gotcha";
  if (!Q_strcmp(humanState.question,"what map do you usually play?"))
   line = Word(phrase,"dust") ? "dust is a classic" : "nice map pick";
 }
 if (room && selected && !identity && !greeting) {
  const char *style=ChatStyle(selected);
  if (Word(phrase,"gg")) line="gg";
  else if (Word(phrase,"lol") || Word(phrase,"haha")) line="lmao";
  else if (Word(phrase,"rink")) line="rink gets your vote";
  else if (Word(phrase,"canal")) line="canal it is";
  else {
   static unsigned turn=0;
   const char *responses[][3]={{"fair","yeah","gotcha"},{"fair point","go on","i hear you"},
      {"i get you","that's fair","yeah, i see it"},{"you reckon?","sure lol","if you say so"},
      {"oh yeah?","go on, i'm listening","what makes you say that?"},{"gotcha","fair enough","yeah i hear you"}};
   int row=!Q_strcmp(style,"quiet")?0:!Q_strcmp(style,"dry")?1:!Q_strcmp(style,"sweet")?2:
           !Q_strcmp(style,"rude")?3:!Q_strcmp(style,"talkative")?4:5;
   line=responses[row][turn++%3];
  }
 }
 bool keepLocalQuip = false;
 if (selected && !teamOnly && !tagalog && SeaPublicFfa()) {
  const int locale = ExchangeLanguage(selected);
  const char *local = SeaFfaChat::reaction(line, locale, Flag("sw_toggle"));
  keepLocalQuip = local && (identity || greeting || Word(phrase,"gg") || Word(phrase,"lol") ||
                             Word(phrase,"haha") || Word(phrase,"rink") || Word(phrase,"canal"));
  if (!local && room) {
   const char *style = ChatStyle(selected);
   const char *cue = !strcmp(style,"talkative") ? "go on" : !strcmp(style,"rude") ? "you reckon?" : "fair";
   local = SeaFfaChat::reaction(cue, locale, true);
  }
  if (local) line = local;
 }
 if (room && selected && textChat.value && !IsSilentSubstitute(selected) && !SimulatedAway(selected)) {
  auto &pending=State(selected).reply;
  if (pending.active && pending.exchange>=0) pending.active=false;
 }
 if (selected && Queue(selected, speaker, teamOnly, line, false, answering || room)) {
  if (room) {
   ScheduleTyping(State(selected).reply,gpGlobals->time+RANDOM_FLOAT(1.5f,4.0f));
   for (int i=1;i<=gpGlobals->maxClients;++i) {
    auto *p=Player(i);
    if (!p || !p->IsBot() || !CanHear(p,speaker,false)) continue;
    auto &pending=State(p).reply;
    if (pending.active && pending.exchange>=0 && pending.subjectSlot==selected->entindex()
        && CompetitiveBotPolicy::SameRecipient(pending.subject,Identity(selected))) pending.active=false;
   }
  }
		if (!identity && !keepLocalQuip) {
   char turn[97];
   if (answering) Q_snprintf(turn,sizeof(turn),"Q: %.40s A: %s",humanState.question,text);
   AskAi(selected,speaker,teamOnly,answering ? turn : text);
  }
  State(selected).reply.conversational=true;
		humanState.nextOrder = gpGlobals->time + 2.0f;
	}
}

void Complain(CBasePlayer *victim,CBasePlayer *actor,const char *kind)
{
 if (!Enabled() || Completed() || Ffa() || !victim || !actor || victim==actor || !victim->IsBot()
     || !victim->IsAlive() || !actor->IsAlive() || !CombatTeam(victim) || victim->m_iTeam!=actor->m_iTeam) return;
 auto *bot=static_cast<CCSBot *>(victim);auto &state=State(bot);
 if(gpGlobals->time<state.nextComplaint || gpGlobals->time<nextComplaint[bot->m_iTeam]) return;
 char subject[64],line[91];CleanName(actor,subject);
 Q_snprintf(line,sizeof(line),!Q_strcmp(kind,"team_flash")?"hey %s, please stop blinding us":"%s, watch your fire please",subject);
 auto *listener=actor->IsBot()?nullptr:actor;
 if(!Queue(bot,listener,true,line,true)) return;
 state.reply.subjectSlot=actor->entindex();state.reply.subject=Identity(actor);
 state.hurtActor=actor->entindex();state.hurtId=GETPLAYERUSERID(actor->edict());state.hurtAt=gpGlobals->time;
 state.nextComplaint=gpGlobals->time+20;nextComplaint[bot->m_iTeam]=gpGlobals->time+8;
 AskAi(bot,listener,true,line,kind,actor); // Sidecar caches a free subject template, no model request.
}
void Blinded(CBasePlayer *victim,CBaseEntity *actor,float hold,int alpha)
{
 if(actor && actor->IsPlayer() && alpha>=200 && hold>=.2f)
  Complain(victim,static_cast<CBasePlayer *>(actor),"team_flash");
}

void Event(GameEventType event, CBaseEntity *entity, CBaseEntity *other)
{
 if(!Enabled() || Completed())return;
 TacticsEvent(event,entity,other);
 if(event>=EVENT_RADIO_COVER_ME && event<=EVENT_RADIO_STORM_THE_FRONT && entity && entity->IsPlayer()) {
  auto *human=static_cast<CBasePlayer *>(entity);if(!human->IsBot() && human->IsAlive() && CombatTeam(human)){humanCaptainUntil[human->m_iTeam]=gpGlobals->time+600;humanLeaderSlot[human->m_iTeam]=human->entindex();humanLeaderId[human->m_iTeam]=GETPLAYERUSERID(human->edict());plans[human->m_iTeam].active=false;}
 }
 if(Ffa())return;
 if(event==EVENT_PLAYER_TOOK_DAMAGE && entity && other && entity->IsPlayer() && other->IsPlayer())
  Complain(static_cast<CBasePlayer *>(entity),static_cast<CBasePlayer *>(other),"team_damage");
 if(!roundChat.value) return;
	if(event==EVENT_ROUND_START)for(int i=1;i<=gpGlobals->maxClients;++i){auto *p=Player(i);if(p && p->IsBot() && p->IsAlive())PingComplaint(static_cast<CCSBot *>(p),false);}
	if (event == EVENT_BOMB_PLANTED) TeamLine(TERRORIST, "hold site pls", true);
	if (event == EVENT_BOMB_DEFUSING && entity && entity->IsPlayer() && static_cast<CBasePlayer *>(entity)->IsBot())
		Queue(static_cast<CCSBot *>(entity), nullptr, true, "cover me", true);
	if (event == EVENT_TERRORISTS_WIN || event == EVENT_CTS_WIN) {
		TeamName winner = event == EVENT_TERRORISTS_WIN ? TERRORIST : CT;
		if (RANDOM_LONG(1, 100) <= 35) TeamLine(winner, "nice");
		if (RANDOM_LONG(1, 100) <= 35) TeamLine(winner == CT ? TERRORIST : CT, "nt");
	}
}
}
