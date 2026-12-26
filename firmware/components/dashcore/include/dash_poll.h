#pragma once
#include "dash_config.h"
#include "zv_sdo.h"

namespace dash {

// Status values the dash always wants, whatever page is showing.
constexpr uint16_t kIdOpmode = 2002;
constexpr uint16_t kIdLasterr = 2004;
constexpr uint16_t kIdIdc = 2012;      // pack current, for the fuse heating estimate (10 Hz)

// Rebuild the SDO poll list for the page on screen: its tiles at their own rate, plus opmode,
// lasterr, pack current (fuse estimate) and the "vehicle moving" value used by the edit lock. Other pages are not polled,
// which keeps bus load bounded by what is visible (max 12 tiles + 4).
void buildPollList(const DashConfig& cfg, int page, SdoPoller& poller);

}  // namespace dash
