// Demo source: a stand-in ZombieVerter that drives the WLTC Class 3b cycle with a simple
// longitudinal EV model, and answers the dash's own SDO read requests in-process.
//
// It never touches the CAN bus. The firmware stops the TWAI driver while the demo runs, sends
// each poll request here instead, and feeds the reply back into the same SdoPoller and
// SignalStore path that live data uses, so the demo exercises every UI path end to end.
#pragma once
#include <cstdint>

#include "can_frame.h"

namespace dash {

constexpr int kWltcSeconds = 1800;
extern const uint16_t kWltc3b[kWltcSeconds + 1];  // 0.1 km/h, 1 Hz

// Speed on the cycle at time t (s), linearly interpolated; wraps after 1800 s.
float wltcSpeedKph(float t);
// Phase name at time t: "LOW", "MEDIUM", "HIGH", "EXTRA HIGH".
const char* wltcPhase(float t);

struct DemoVehicle {
    // RX-7 FD conversion, rough numbers: they only need to look plausible on the dash.
    float massKg = 1450;
    float cdA = 0.56f;           // Cd 0.31 x 1.8 m2
    float crr = 0.011f;
    float wheelRadiusM = 0.31f;
    float gearRatio = 7.0f;      // motor rpm / wheel rpm
    float driveEff = 0.88f;      // battery to wheel, motoring
    float regenEff = 0.70f;      // wheel to battery, braking
    float regenLimitKw = 40;
    float auxKw = 0.6f;
    float packKwh = 40;
    int cellsSeries = 96;
    float packROhm = 0.10f;
    float startSoc = 85;
};

class DemoZv {
public:
    explicit DemoZv(const DemoVehicle& v = DemoVehicle()) : v_(v) { reset(); }
    void reset();
    // Advance the model to cycle time t (s, monotonic; wraps every 1800 s). Steps at <= 0.5 s.
    void advanceTo(float t);
    float cycleTime() const { return t_; }
    // Value of a ZombieVerter parameter id in its display unit; `known` false for unmodelled ids.
    float value(uint16_t id, bool* known = nullptr) const;
    // Answers a 0x600+node SDO upload request exactly as the ZombieVerter would (expedited
    // 4-byte reply, value x32, abort 0x06020000 for unknown ids). Anything else gets no reply.
    bool handle(const CanFrame& req, CanFrame& rep, uint8_t nodeId = 3) const;

    // Model state, exposed for tests.
    float speedKph = 0, powerKw = 0, idcA = 0, udcV = 0, soc = 0, kwhUsed = 0, distKm = 0;
    float tMotor = 0, tInv = 0, tCell = 0;

private:
    void step(float dt);
    DemoVehicle v_;
    float t_ = 0;
    float prevV_ = 0;
};

}  // namespace dash
