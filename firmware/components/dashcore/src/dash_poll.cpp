#include "dash_poll.h"

namespace dash {

void buildPollList(const DashConfig& cfg, int page, SdoPoller& poller) {
    poller.clear();
    if (page < 0 || page >= kPages) page = 0;
    for (const TileCfg& t : cfg.pages[page].tiles)
        if (t.paramId) poller.subscribe(t.paramId, ratePeriodMs(t.rate));
    poller.subscribe(kIdOpmode, 250);
    poller.subscribe(kIdLasterr, 500);
    poller.subscribe(kIdIdc, 100);
    if (cfg.settings.movingParamId) poller.subscribe(cfg.settings.movingParamId, 250);
}

}  // namespace dash
