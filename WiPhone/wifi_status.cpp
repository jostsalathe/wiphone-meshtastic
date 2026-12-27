/*
 * wifi_status.cpp — see wifi_status.h. Pure: the host suite compiles this file as it ships.
 */
#include "wifi_status.h"

WifiVerdict wifiStatusDecide(const WifiStatusIn& in) {
  WifiVerdict v = { WLS_IDLE, 0 };
  // The owner's own choices first: a phone switched off is not "failed".
  if (in.radioOff) {
    v.state = WLS_OFF;
    return v;
  }
  if (in.blocked) {
    v.state = WLS_PAUSED;
    return v;
  }
  if (in.userDisabled) {
    v.state = WLS_USER_OFF;
    return v;
  }
  if (in.connected) {
    v.state = WLS_CONNECTED;
    return v;
  }
  if (in.linked) {
    const bool late = in.linkedForMs >= WIFI_DHCP_MS;
    v.state = late ? WLS_FAILED : WLS_GETTING_IP;
    v.code = late ? WIFI_FAIL_NO_IP : 0;
    return v;
  }
  v.code = in.failCode;
  if (in.loginRunning) {              // also when it is the core's own retry after a failure
    v.state = WLS_CONNECTING;
    return v;
  }
  if (in.joinOpen && !in.failedSinceJoin) {
    if (in.joinAgeMs < WIFI_ATTEMPT_MS) {
      v.state = WLS_CONNECTING;       // `code` still carries why the attempt BEFORE this failed
      return v;
    }
    v.state = WLS_FAILED;
    v.code = in.sawAp ? WIFI_FAIL_LOGIN : WIFI_FAIL_NO_ANSWER;
    return v;
  }
  if (in.failCode) {
    v.state = WLS_FAILED;
    return v;
  }
  v.state = in.hasNetwork ? WLS_IDLE : WLS_NO_NETWORK;
  return v;
}

const char* wifiStateTitle(WifiLinkState s) {
  switch (s) {
  case WLS_OFF:        return "WiFi is off";
  case WLS_USER_OFF:   return "Disconnected by you";
  case WLS_PAUSED:     return "Paused";
  case WLS_NO_NETWORK: return "No network saved";
  case WLS_CONNECTING: return "Connecting...";
  case WLS_GETTING_IP: return "Getting an address...";
  case WLS_CONNECTED:  return "Connected";
  case WLS_FAILED:     return "Failed";
  case WLS_IDLE:
  default:             return "Not connected";
  }
}

/* The numbers are IDF 5.5's wifi_err_reason_t. Several mean different things to a person on a
 * password network and on an 802.1X one, and a reason is only what the driver concluded: the hints
 * say what to check, not what is certainly wrong. */
enum FailKind { FK_OTHER, FK_NOT_FOUND, FK_SECURITY, FK_WEAK, FK_LOGIN, FK_HANDSHAKE, FK_NO_REPLY,
                FK_KICKED, FK_FULL, FK_LOST, FK_NO_IP, FK_SETUP, FK_START };

static FailKind failKind(unsigned code) {
  switch (code) {
  case 201:                                   // NO_AP_FOUND
    return FK_NOT_FOUND;
  case 210: case 211:                         // no AP with compatible security / auth mode
  case 10: case 11: case 18: case 19: case 20: case 21: case 22: case 24: case 29:
    return FK_SECURITY;
  case 212:                                   // NO_AP_FOUND_IN_RSSI_THRESHOLD
    return FK_WEAK;
  case 23: case 202:                          // 802_1X_AUTH_FAILED, AUTH_FAIL
    return FK_LOGIN;
  case 15: case 204:                          // the two key-handshake timeouts
  case WIFI_FAIL_LOGIN:
    return FK_HANDSHAKE;
  case 2: case 4: case 34: case 39: case 203: case 205: case 208: case WIFI_FAIL_NO_ANSWER:
    return FK_NO_REPLY;
  case 3: case 6: case 7: case 8: case 9: case 47:
    return FK_KICKED;
  case 5:                                     // ASSOC_TOOMANY
    return FK_FULL;
  case 200:                                   // BEACON_TIMEOUT
    return FK_LOST;
  case WIFI_FAIL_NO_IP:
    return FK_NO_IP;
  case WIFI_FAIL_SETUP:
    return FK_SETUP;
  case WIFI_FAIL_START:
    return FK_START;
  default:
    return FK_OTHER;
  }
}

const char* wifiFailTitle(unsigned code, bool enterprise) {
  switch (failKind(code)) {
  case FK_NOT_FOUND: return "Network not found";
  case FK_SECURITY:  return "Security does not match";
  case FK_WEAK:      return "Signal too weak";
  case FK_LOGIN:     return enterprise ? "Login failed" : "Wrong password?";
  case FK_HANDSHAKE: return enterprise ? "Login timed out" : "Wrong password?";
  case FK_NO_REPLY:  return "No answer";
  case FK_KICKED:    return enterprise ? "Network ended the login" : "Dropped by the network";
  case FK_FULL:      return "Access point is full";
  case FK_LOST:      return "Signal lost";
  case FK_NO_IP:     return "No address received";
  case FK_SETUP:     return "Login settings refused";
  case FK_START:     return "Login did not start";
  case FK_OTHER:
  default:           return "Connection failed";
  }
}

const char* wifiFailHint(unsigned code, bool enterprise) {
  switch (failKind(code)) {
  case FK_NOT_FOUND: return "Out of range, or wrong name";
  case FK_SECURITY:  return enterprise ? "No WPA3 Enterprise offered" : "Check the Security setting";
  case FK_WEAK:      return "Move closer";
  case FK_LOGIN:     return enterprise ? "Check user, password, server" : "Or the signal is weak";
  case FK_HANDSHAKE: return enterprise ? "Often a weak signal" : "Or the signal is weak";
  case FK_NO_REPLY:  return "Often a weak signal";
  case FK_KICKED:    return enterprise ? "Weak signal, or login refused" : "Weak signal, or it is busy";
  case FK_FULL:      return "Try another place";
  case FK_LOST:      return "Out of range?";
  case FK_NO_IP:     return "Joined, but DHCP is silent";
  case FK_SETUP:     return "Check the Enterprise page";
  case FK_START:     return "Phone error, not your settings";
  case FK_OTHER:
  default:           return "The code may say more";
  }
}
