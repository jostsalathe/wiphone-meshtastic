/*
 * test_wifistatus.cpp — wifi_status.cpp: what the screen says about WiFi.
 *
 * Pinned: the owner's own "off" is never reported as a failure; a failure stays readable while the
 * phone retries; an attempt that never gets an answer does not read "Connecting..." for ever; every
 * reason has words, short enough for one line; 802.1X and password networks get their own advice.
 */
#include "../WiPhone/wifi_status.h"

#include <stdio.h>
#include <string.h>

static int g_pass = 0, g_fail = 0;

static void ok(bool cond, const char* what) {
  if (cond) {
    g_pass++;
  } else {
    g_fail++;
    printf("  \033[31mFAIL\033[0m %s\n", what);
  }
}

static WifiStatusIn base() {
  WifiStatusIn in;
  memset(&in, 0, sizeof(in));
  in.hasNetwork = true;
  return in;
}

static bool is(const WifiStatusIn& in, WifiLinkState s, unsigned code) {
  const WifiVerdict v = wifiStatusDecide(in);
  return v.state == s && v.code == code;
}

static void testOwnerWins() {
  WifiStatusIn in = base();
  in.failCode = 201;
  in.joinOpen = true;
  in.radioOff = true;
  ok(is(in, WLS_OFF, 0), "switched off is OFF, whatever failed before");
  in.radioOff = false;
  in.userDisabled = true;
  ok(is(in, WLS_USER_OFF, 0), "Disconnect is not a failure");
  in.blocked = true;
  ok(is(in, WLS_PAUSED, 0), "a game or hotspot reads paused");
}

static void testOneJoin() {
  WifiStatusIn in = base();
  ok(is(in, WLS_IDLE, 0), "nothing tried yet");
  in.hasNetwork = false;
  ok(is(in, WLS_NO_NETWORK, 0), "nothing saved");
  in = base();
  in.joinOpen = true;
  ok(is(in, WLS_CONNECTING, 0), "join begun");
  in.joinAgeMs = WIFI_ATTEMPT_MS - 1;
  ok(is(in, WLS_CONNECTING, 0), "still connecting just before the limit");
  in.joinAgeMs = WIFI_ATTEMPT_MS;
  ok(is(in, WLS_FAILED, WIFI_FAIL_NO_ANSWER), "silence becomes a failure");
  in.loginRunning = in.sawAp = true;
  ok(is(in, WLS_CONNECTING, 0), "a login still running stays 'connecting' past the limit");
  in.loginRunning = false;
  ok(is(in, WLS_FAILED, WIFI_FAIL_LOGIN), "a login that never finished says so");
  in.linked = true;
  ok(is(in, WLS_GETTING_IP, 0), "logged in, no address yet");
  in.linkedForMs = WIFI_DHCP_MS;
  ok(is(in, WLS_FAILED, WIFI_FAIL_NO_IP), "no address in time");
  in.connected = true;
  in.failCode = 23;
  ok(is(in, WLS_CONNECTED, 0), "an address wins over everything before it");
}

static void testFailureStaysReadable() {
  WifiStatusIn in = base();
  in.joinOpen = true;
  in.failedSinceJoin = true;
  in.failCode = 23;
  ok(is(in, WLS_FAILED, 23), "the login failure shows at once");
  in.joinAgeMs = WIFI_ATTEMPT_MS * 2;
  ok(is(in, WLS_FAILED, 23), "...and is not replaced by the timeout");
  in.loginRunning = true;
  ok(is(in, WLS_CONNECTING, 23), "the core's own retry, logging in, reads 'connecting'");
  in.loginRunning = false;
  in.failedSinceJoin = false;
  in.joinAgeMs = 0;
  ok(is(in, WLS_CONNECTING, 23), "a retry keeps the previous reason");
  in.joinOpen = false;
  ok(is(in, WLS_FAILED, 23), "between retries it still shows");
}

static void testWords() {
  for (unsigned c = 0; c <= 1004; c++) {
    for (int e = 0; e < 2; e++) {
      const char* t = wifiFailTitle(c, e != 0);
      const char* h = wifiFailHint(c, e != 0);
      if (!t || !h || !t[0] || !h[0] || strlen(t) > 24 || strlen(h) > 30) {
        ok(false, "every code has a title of <= 24 and a hint of <= 30 characters");
        return;
      }
    }
  }
  ok(true, "words for every code");
  for (int s = WLS_OFF; s <= WLS_FAILED; s++) {
    ok(strlen(wifiStateTitle((WifiLinkState)s)) <= 24, "state title fits");
  }
  ok(!strcmp(wifiFailTitle(23, true), "Login failed"), "802.1X refusal");
  ok(!strcmp(wifiFailTitle(202, false), "Wrong password?"), "password refusal");
  ok(!strcmp(wifiFailTitle(201, true), "Network not found"), "out of range");
  ok(strstr(wifiFailHint(211, true), "WPA3") != NULL, "an AP without WPA3 Enterprise says so");
  ok(!strstr(wifiFailTitle(204, true), "password"), "an 802.1X timeout does not blame the password");
}

int main() {
  testOwnerWins();
  testOneJoin();
  testFailureStaysReadable();
  testWords();
  printf("\n%d passed, %d failed\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
