// STEP-filer (ISO 10303-21, AP203/AP214/AP242): flatene i CAD-modellen gjøres om til trekanter i mm
#pragma once
#include <array>
#include <atomic>
#include <string>
#include <vector>

struct StepInfo {
  int solids = 0, open = 0;  // hele legemer, og flatesett uten volum. De siste leses bare når filen ikke har legemer
  int faces = 0, bad = 0;    // flater i alt, og flater som ikke kunne leses
  double tol = 0;            // største avvik mellom trekantene og flatene (mm)
};
bool isStep(const std::string& data);
// Tre hjørner per trekant, mot klokken sett utenfra. false med melding i err når filen ikke kan brukes
bool loadStep(const std::string& data, std::vector<std::array<float, 3>>& tri, StepInfo& info, std::string& err, double tol = 0.005, const std::atomic<bool>* quit = nullptr);
