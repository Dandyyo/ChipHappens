// Kontroller som trenger verktøymålene
#pragma once
#include <string>
#include <vector>

#include "../engine/machine.h"
#include "tools.h"

// Går spindelen feil vei for verktøyet? texts: verktøykommentarene
std::vector<nc::Prob> spinDirProbs(const nc::Machine& m, const std::vector<ToolDef>& defs, const std::vector<std::string>& texts);
// Sier kommentaren at verktøyet er venstreskjærende (LH, L.H., venstre)?
bool leftHand(const std::string& text);
