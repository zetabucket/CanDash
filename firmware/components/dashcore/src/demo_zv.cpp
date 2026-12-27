#include "demo_zv.h"

#include <cmath>
#include <cstring>

#include "params_table.h"

namespace dash {

float wltcSpeedKph(float t) {
    t = std::fmod(t, (float)kWltcSeconds);
    if (t < 0) t += kWltcSeconds;
    int i = (int)t;
    float f = t - i;
    return (kWltc3b[i] * (1 - f) + kWltc3b[i + 1] * f) * 0.1f;
}

const char* wltcPhase(float t) {
    t = std::fmod(t, (float)kWltcSeconds);
    if (t < 589) return "LOW";
    if (t < 1022) return "MEDIUM";
    if (t < 1477) return "HIGH";
    return "EXTRA HIGH";
}

void DemoZv::reset() {
    t_ = 0;
    prevV_ = 0;
    speedKph = powerKw = idcA = kwhUsed = distKm = 0;
    soc = v_.startSoc;
    udcV = v_.cellsSeries * 3.95f;
    tMotor = 35;
    tInv = 32;
    tCell = 24;
}

void DemoZv::advanceTo(float t) {
    if (t < t_) {  // time went backwards: restart the model
        reset();
    }
    while (t_ < t) {
        float dt = t - t_ < 0.5f ? t - t_ : 0.5f;
        t_ += dt;
        step(dt);
    }
}

void DemoZv::step(float dt) {
    const float g = 9.81f, rho = 1.2f;
    float v = wltcSpeedKph(t_) / 3.6f;
    float a = (v - prevV_) / dt;
    prevV_ = v;
    float fWheel = v_.massKg * a + v_.massKg * g * v_.crr * (v > 0.1f ? 1.f : 0.f) + 0.5f * rho * v_.cdA * v * v;
    float pWheelKw = fWheel * v / 1000;
    float pBattKw = pWheelKw >= 0 ? pWheelKw / v_.driveEff : -std::fmin(-pWheelKw * v_.regenEff, v_.regenLimitKw);
    pBattKw += v_.auxKw;

    // Pack: OCV from SOC, IR drop
    float ocvCell = 3.30f + 0.0085f * soc;  // ~3.3 V empty, ~4.15 V full
    float ocv = ocvCell * v_.cellsSeries;
    float i = pBattKw * 1000 / ocv;
    for (int k = 0; k < 2; ++k) i = pBattKw * 1000 / (ocv - i * v_.packROhm);
    udcV = ocv - i * v_.packROhm;
    idcA = i;
    powerKw = pBattKw;
    speedKph = v * 3.6f;
    kwhUsed += pBattKw * dt / 3600;
    soc = v_.startSoc - 100 * kwhUsed / v_.packKwh;
    distKm += v * dt / 1000;

    // First-order thermal models: dT/dt = (loss x Rth - (T - ambient)) / tau. Rough values that
    // end a cycle warm but well inside normal limits.
    float lossMotorKw = std::fabs(pWheelKw) * 0.06f, lossInvKw = std::fabs(pBattKw) * 0.03f;
    float lossPackKw = i * i * v_.packROhm / 1000;
    tMotor += dt * (lossMotorKw * 80 - (tMotor - 25)) / 900;
    tInv += dt * (lossInvKw * 120 - (tInv - 25)) / 400;
    tCell += dt * (lossPackKw * 25 - (tCell - 22)) / 3000;
}

float DemoZv::value(uint16_t id, bool* known) const {
    if (known) *known = true;
    float ocvCell = udcV / v_.cellsSeries;
    float rpm = speedKph / 3.6f / (2 * 3.14159265f * v_.wheelRadiusM) * 60 * v_.gearRatio;
    switch (id) {
        // Limit settings, read back by the dash's limit watch. Set tight on purpose so the demo
        // shows a breach: hard pulls in the Extra High phase pass idcmax, and the inverter
        // heatsink passes tmphsmax near the end of the cycle.
        case 20: return v_.cellsSeries * 4.20f;      // udclim
        case 19: return v_.cellsSeries * 3.20f;      // udcmin
        case 21: return 100;                         // idcmax
        case 22: return -80;                         // idcmin (regen)
        case 15: return 9000;                        // revlim
        case 23: return 70;                          // tmphsmax
        case 24: return 90;                          // tmpmmax
        case 93: return 4.20f;                       // BMS_VmaxLimit
        case 92: return 3.20f;                       // BMS_VminLimit
        case 95: return 50;                          // BMS_TmaxLimit
        case 94: return 0;                           // BMS_TminLimit
        // RX7 fault interface v3, consistent with the limits above: INVHOT (red bit 10) past
        // tmphsmax, HOTDERATE (amber bit 3) in the last 10 C before it or with the motor hot,
        // SOCLOW (amber bit 2) under 15 %. All checks switched on, contactors Ok.
        case 2306: return 3;                                                   // ContStat Ok
        case 2400: return tInv > 70 ? (float)(1u << 10) : 0;                   // FltRed
        case 2401: return (float)(((tInv > 60 || tMotor > 80) ? 1u << 3 : 0) | (soc < 15 ? 1u << 2 : 0));
        case 2402: return 0x3FFF;                                              // FltRedEn
        case 2403: return 0x3FF;                                               // FltAmbEn
        case 2002: return 1;                         // opmode Run
        case 2004: return 0;                         // lasterr none
        case 2006: return udcV;                      // udc
        case 2011: return powerKw;                   // power
        case 2012: return idcA;                      // idc
        case 2013: return kwhUsed;                   // KWh
        case 2015: return soc;                       // SOC
        case 2016: return rpm;                       // speed (motor rpm)
        case 2017: return speedKph;                  // Veh_Speed
        case 2028: return tInv;                      // tmphs
        case 2029: return tMotor;                    // tmpm
        case 2031: return 13.8f;                     // uaux
        case 2084: return ocvCell - 0.012f;          // BMS_Vmin
        case 2085: return ocvCell + 0.010f;          // BMS_Vmax
        case 2009: return 0.022f;                    // deltaV
        case 2086: return tCell - 2;                 // BMS_Tmin
        case 2087: return tCell + 2;                 // BMS_Tmax
        case 2103: return tCell;                     // BMS_Tavg
        case 2088: return 120;                       // BMS_ChargeLim
        case 2104: return 2.4e6f;                    // BMS_Isolation
        case 2050: return 0;                         // PlugDet
        default:
            if (known) *known = false;
            return 0;
    }
}

bool DemoZv::handle(const CanFrame& req, CanFrame& rep, uint8_t nodeId) const {
    if (req.id != 0x600u + nodeId || req.len != 8 || req.extended || req.data[0] != 0x40) return false;
    uint16_t index = req.data[1] | (req.data[2] << 8);
    uint16_t id = ((index & 0xFF) << 8) | req.data[3];
    rep = CanFrame{};
    rep.id = 0x580u + nodeId;
    rep.len = 8;
    std::memcpy(rep.data, req.data, 4);
    int32_t v;
    if ((index & 0xFF00) != 0x2100 || !findParam(id)) {
        rep.data[0] = 0x80;
        v = 0x06020000;
    } else {
        rep.data[0] = 0x43;
        v = (int32_t)std::lround(value(id) * 32.0f);  // unmodelled ids read as 0, like an idle ZV
    }
    for (int i = 0; i < 4; ++i) rep.data[4 + i] = (uint8_t)(v >> (8 * i));
    return true;
}

}  // namespace dash
