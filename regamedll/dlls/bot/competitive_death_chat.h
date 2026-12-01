// Reviewed victim reactions from facedev0/cs2-chat-toxicity-5m, matched
// against lower(trim(turn.text)) in train-00000-of-00001.parquet.
#pragma once
#include <cstring>

namespace DeathChat {
template <std::size_t N>
inline const char *pick(const char *const (&lines)[N], unsigned choice) {
 return lines[choice % N];
}

inline const char *line(const char *weapon, bool headshot, unsigned choice) {
 if (!std::strcmp(weapon, "awp")) {
  static const char *const lines[] = {
   "nice awp", "awp crutch", "holy awp crutch", "nice awp bro",
   "awp god", "awp diff", "awp demon", "holy awp",
   "awp crutch lol"
  };
  return pick(lines, choice);
 }
 if (!std::strcmp(weapon, "scout")) {
  static const char *const lines[] = {
   "nice scout", "scout demon", "scout god", "out scouted",
   "scout diff", "crazy scout shot", "good shot with the scout", "scout crutch"
  };
  return pick(lines, choice);
 }
 if (!std::strcmp(weapon, "sg550") || !std::strcmp(weapon, "g3sg1")) {
  static const char *const lines[] = {
   "auto sniper lmao", "auto sniper really", "auto sniper bro", "auto sniper cmon man",
   "holy auto sniper", "nice auto sniper", "auto sniper is too op"
  };
  return pick(lines, choice);
 }
 if (!std::strcmp(weapon, "knife")) {
  static const char *const lines[] = {
   "nice knife", "good knife", "knife??", "nice knife kill",
   "getting knifed lmao", "sick knife", "lol nice knife"
  };
  return pick(lines, choice);
 }
 if (!std::strcmp(weapon, "grenade") || !std::strcmp(weapon, "hegrenade")) {
  static const char *const lines[] = {
   "nice nade", "holy nade", "what a nade", "crazy nade",
   "insane nade", "lucky nade", "sick nade", "nice nade lmao"
  };
  return pick(lines, choice);
 }
 if (headshot) {
  static const char *const lines[] = {
   "nice headshot", "lucky headshot", "what a headshot", "crazy headshot",
   "headshot demon", "lucky ass headshot", "nice headshot bro"
  };
  return pick(lines, choice);
 }
 if (!std::strcmp(weapon, "deagle")) {
  static const char *const lines[] = {
   "nice deagle", "nice deag shot", "deagle demon", "sick deag",
   "nice deagle aim", "deagle god"
  };
  return pick(lines, choice);
 }
 if (!std::strcmp(weapon, "m3") || !std::strcmp(weapon, "xm1014")) {
  static const char *const lines[] = {
   "nice shotgun", "shotgun crutch", "crazy shotgun", "holy shotgun crutch",
   "bro wtf shotgun ok"
  };
  return pick(lines, choice);
 }
 if (!std::strcmp(weapon, "glock18")) {
  static const char *const lines[] = {
   "nice glock", "glock god", "died to glock lmao", "by glock? wtf",
   "glock demon"
  };
  return pick(lines, choice);
 }
 if (!std::strcmp(weapon, "usp")) {
  static const char *const lines[] = {
   "nice usp", "usp god", "insane usp", "nice usp bro",
   "bro is a usp god"
  };
  return pick(lines, choice);
 }
 if (!std::strcmp(weapon, "ak47")) {
  static const char *const lines[] = {
   "nice ak", "nice ak bro", "good ak", "crazy ak"
  };
  return pick(lines, choice);
 }
 if (!std::strcmp(weapon, "m4a1")) {
  static const char *const lines[] = {
   "nice m4", "sick m4", "good m4"
  };
  return pick(lines, choice);
 }
 if (!std::strcmp(weapon, "p90")) {
  static const char *const lines[] = {
   "nice p90", "p90 god", "holy p90", "nice p90 man"
  };
  return pick(lines, choice);
 }
 if (!std::strcmp(weapon, "mp5navy")) {
  static const char *const lines[] = {
   "mp5 diff", "mp5 demon"
  };
  return pick(lines, choice);
 }
 if (!std::strcmp(weapon, "famas")) {
  static const char *const lines[] = {
   "nice famas", "famas so good", "ban the famas holy"
  };
  return pick(lines, choice);
 }
 if (!std::strcmp(weapon, "galil")) {
  static const char *const lines[] = {
   "nice galil", "good galil", "galil good gun"
  };
  return pick(lines, choice);
 }
 if (!std::strcmp(weapon, "aug")) {
  static const char *const lines[] = {
   "nice aug", "aug crutch", "aug wtf", "nice aug aim"
  };
  return pick(lines, choice);
 }
 if (!std::strcmp(weapon, "mac10")) {
  static const char *const lines[] = {
   "nice mac10", "crazy mac10", "good skill with mac10"
  };
  return pick(lines, choice);
 }
 if (!std::strcmp(weapon, "ump45")) {
  static const char *const lines[] = {
   "nice ump", "wtf its an ump"
  };
  return pick(lines, choice);
 }
 if (!std::strcmp(weapon, "m249")) {
  static const char *const lines[] = {
   "lmao m249", "m249 good gun"
  };
  return pick(lines, choice);
 }
 if (!std::strcmp(weapon, "fiveseven")) {
  static const char *const lines[] = {
   "sick five seven", "five seven too good"
  };
  return pick(lines, choice);
 }
 if (!std::strcmp(weapon, "elite")) {
  static const char *const lines[] = {
   "nice dualies", "dualies god"
  };
  return pick(lines, choice);
 }
 return nullptr;
}
}
