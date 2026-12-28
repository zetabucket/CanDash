// Minimal ZombieVerter SDO server for the simulator: answers 0x603 reads with a scripted drive
// cycle, aborts unknown ids exactly like libopeninv (0x06020000), and ignores everything else.
#pragma once
#include <cmath>
#include <cstring>

#include "can_frame.h"
#include "params_table.h"

struct FakeZv {
    enum Scenario { Drive, Hot, Charge } scenario = Drive;
    bool online = true;
    float t = 0;  // seconds
    // RX7 fault interface v3: active masks, check-enabled masks, contactor watchdog state
    uint32_t fltRed = 0, fltAmber = 0, fltRedEn = 0x3FFF, fltAmbEn = 0x3FF;
    int contStat = 3;  // Ok

    float value(uint16_t id) {
        float speed = 60 + 40 * std::sin(t * 0.3f);
        float power = 45 + 70 * std::sin(t * 0.9f);
        if (scenario == Charge) { speed = 0; power = -6.6f; }
        float idc = power * 1000 / 340.0f;
        switch (id) {
            case 2002: return scenario == Charge ? 4 : 1;               // opmode Run / Charge
            case 2004: return scenario == Hot ? 12 : 0;                 // lasterr TMPMMAX
            case 2003: return scenario == Charge ? 1 : 0;               // chgtyp AC
            case 2006: return 342.5f - idc * 0.05f;                     // udc
            case 2011: return power;
            case 2012: return idc;
            case 2013: return 31.4f;                                    // KWh
            case 2015: return 68;                                       // SOC
            case 2017: return speed;                                    // Veh_Speed
            case 2016: return speed * 95.0f;                            // motor rpm
            case 2029: return scenario == Hot ? 126 : 74;               // tmpm
            case 2028: return scenario == Hot ? 71 : 48;                // tmphs
            case 2087: return 33;                                       // BMS_Tmax
            case 2086: return 27;                                       // BMS_Tmin
            case 2103: return 30;
            case 2084: return 3.712f;                                   // BMS_Vmin
            case 2085: return 3.741f;
            case 2009: return 0.029f;                                   // deltaV
            case 2088: return 120;
            case 2104: return 2.4e6f;                                   // BMS_Isolation Ohm
            case 2031: return 13.8f;                                    // uaux
            case 2050: return scenario == Charge ? 1 : 0;               // PlugDet
            case 2049: return 32;                                       // PilotLim
            case 2048: return 32;                                       // CableLim
            case 2079: return scenario == Charge ? 239 : 0;             // AC_Volts
            case 2089: return scenario == Charge ? 27.6f : 0;           // AC_Amps
            case 2078: return 41;                                       // ChgTemp
            case 2090: return 54;                                       // ChgT
            case 2306: return contStat;                                 // ContStat
            case 2400: return fltRed;                                   // FltRed
            case 2401: return fltAmber;                                 // FltAmber
            case 2402: return fltRedEn;
            case 2403: return fltAmbEn;
            // Limit settings (read back by the limit watch). Without these every limit reads 0
            // and the sim shows false breaches.
            case 20: return 403;                                        // udclim
            case 19: return 300;                                        // udcmin
            case 21: return 400;                                        // idcmax
            case 22: return -150;                                       // idcmin
            case 15: return 10000;                                      // revlim
            case 23: return 85;                                         // tmphsmax
            case 24: return 120;                                        // tmpmmax (Hot scenario passes it)
            case 93: return 4.2f;                                       // BMS_VmaxLimit
            case 92: return 3.0f;                                       // BMS_VminLimit
            case 95: return 55;                                         // BMS_TmaxLimit
            case 94: return 0;                                          // BMS_TminLimit
            default: return 0;
        }
    }

    // Returns true and fills reply if the ZombieVerter would answer this frame.
    bool handle(const dash::CanFrame& req, dash::CanFrame& rep) {
        if (!online || req.id != 0x603 || req.len != 8) return false;
        rep = dash::CanFrame{};
        rep.id = 0x583;
        rep.len = 8;
        std::memcpy(rep.data, req.data, 4);
        uint16_t index = req.data[1] | (req.data[2] << 8);
        uint16_t id = ((index & 0xFF) << 8) | req.data[3];
        if (req.data[0] != 0x40) return false;  // the dash must never get here with anything else
        int32_t v;
        if ((index & 0xFF00) != 0x2100 || !dash::findParam(id)) {
            rep.data[0] = 0x80;
            v = 0x06020000;
        } else {
            rep.data[0] = 0x43;
            v = (int32_t)std::lround(value(id) * 32.0f);
        }
        for (int i = 0; i < 4; ++i) rep.data[4 + i] = (uint8_t)(v >> (8 * i));
        return true;
    }
};
