// Human chat prompts, normalized by normalizeTeamPhrase. Reply wording comes
// from the supplied CS2 chat and reviewed multi-speaker dataset exchanges.
#pragma once
#include <cstdio>
#include <cstring>

namespace CompetitiveChat {
inline bool isBoast(const char *text) {
 return !std::strcmp(text, "im better than them") || !std::strcmp(text, "better than ur entire team")
     || !std::strcmp(text, "u guys suck") || !std::strcmp(text, "yall suck");
}

inline const char *comeback(const char *text, unsigned roll, int kills, int deaths,
                            bool bothDead, char (&score)[64]) {
 if (!std::strcmp(text, "nice wh") || !std::strcmp(text, "y cheating") ||
     !std::strcmp(text, "stupid cheater") || !std::strcmp(text, "turn it back on"))
  return roll % 2 ? "just spec replay after this" : "says you :D";
 if (bothDead && (!std::strcmp(text, "you dead xd") || !std::strcmp(text, "ur dead")))
  return "you too :p";
 if (isBoast(text)) {
  if (kills >= 0 && deaths >= kills + 3) {
   std::snprintf(score, sizeof(score), "is that why ur %d-%d?", kills, deaths);
   return score;
  }
  return roll % 2 ? "bro u really think ur good xd" : "who put the bots on easy?";
 }
 if (!std::strcmp(text, "ez") || !std::strcmp(text, "gg fucking ez"))
  return roll % 2 ? "gl next game" : "bro thinks we are trying lmao";
 if (!std::strcmp(text, "whole team throwing")) return "choking*";
 return nullptr;
}
}
