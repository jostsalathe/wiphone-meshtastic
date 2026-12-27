/*
 * wifi_status.h — what the phone tells its OWNER about WiFi: connected, connecting or failed, and
 * why, in words that fit on a 240 px line.
 *
 * wifi_diag.h records why a link dropped for the console and health.log; nothing showed it on the
 * screen, and a failed join looked exactly like WiFi being off (no icon at all).
 *
 * PURE: no Arduino, no IDF headers — tests/test_wifistatus.cpp compiles this file. Networks.cpp
 * (Networks::linkStatus) gathers the inputs; GUI.cpp draws the result.
 */
#ifndef WIPHONE_WIFI_STATUS_H
#define WIPHONE_WIFI_STATUS_H

#include <stdint.h>

enum WifiLinkState : uint8_t {
  WLS_OFF = 0,       // the owner's WiFi switch is off
  WLS_USER_OFF,      // the owner pressed Disconnect (or Forget)
  WLS_PAUSED,        // a game or a hotspot holds the radio
  WLS_NO_NETWORK,    // nothing saved to join
  WLS_IDLE,          // not connected, no attempt running and no failure to report
  WLS_CONNECTING,    // a join is under way (searching, logging in)
  WLS_GETTING_IP,    // logged in, waiting for an address
  WLS_CONNECTED,     // has an address
  WLS_FAILED,        // the last attempt failed, or the link was lost; `code` says why
};

/* Failure codes: an IDF disconnect reason (1..255), or one of these, which never arrive as one. */
#define WIFI_FAIL_NO_ANSWER 1000u   // no result at all within WIFI_ATTEMPT_MS
#define WIFI_FAIL_NO_IP     1001u   // logged in, but no address within WIFI_DHCP_MS
#define WIFI_FAIL_SETUP     1002u   // the profile was refused before anything was sent
#define WIFI_FAIL_START     1003u   // the profile is fine, but the WiFi driver would not start the join

#define WIFI_FAIL_LOGIN    1004u   // an access point answered, but the login never finished

#define WIFI_ATTEMPT_MS 30000u      // the loop quiesces an attempt at this age (WiPhone.ino)
#define WIFI_DHCP_MS    20000u

struct WifiStatusIn {
  bool     radioOff;
  bool     userDisabled;
  bool     blocked;         // a game or a hotspot (wifiStationBlockedBy)
  bool     hasNetwork;      // a saved or current SSID exists
  bool     connected;       // has an IP address
  bool     linked;          // associated and authenticated
  uint32_t linkedForMs;     // valid while linked
  bool     joinOpen;        // a join was begun and has neither succeeded nor been cancelled
  uint32_t joinAgeMs;       // valid while joinOpen
  bool     loginRunning;    // an 802.1X login is running and may take its time (wifiLoginPending)
  bool     sawAp;           // ...or was, during this join
  bool     failedSinceJoin; // ...and a failure has arrived since it began
  unsigned failCode;        // the last failure on this network, 0 = none
};

struct WifiVerdict {
  WifiLinkState state;
  unsigned      code;       // the failure to show (FAILED), or the previous attempt's; 0 = none
};

WifiVerdict wifiStatusDecide(const WifiStatusIn& in);

/* "Connected", "Connecting...", ... For WLS_FAILED use wifiFailTitle(). */
const char* wifiStateTitle(WifiLinkState s);
/* What went wrong, and what to check. Never NULL. `enterprise` = a user/password (802.1X) login. */
const char* wifiFailTitle(unsigned code, bool enterprise);
const char* wifiFailHint(unsigned code, bool enterprise);

#endif  // WIPHONE_WIFI_STATUS_H
