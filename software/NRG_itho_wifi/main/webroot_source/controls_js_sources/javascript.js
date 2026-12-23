
var debug = false;
var remotesRefreshNeeded = false;
var sliderUserInput = 0;
var count = 0;
var itho_low = 0;
var itho_medium = 127;
var itho_high = 255;
var sensor = -1;
var uuid = 0;
var wifistat_to;
var statustimer_to;
var ithostatus_to;
var hastatus_to;
var remotesRefreshInterval;
var rfstatus_to;
var kwh_to;
var co2c_to;
var humc_to;
var saved_status_count = 0;
var current_status_count = 0;
var cachedRemotes = null; // last seen `ithoremotes` payload, used to populate the RF CO2 dropdown on the system settings page
localStorage.setItem("statustimer", 0);
var settingIndex = -1;

// same host and port as the page, so one port is enough behind a firewall or reverse proxy (#425)
var websocketServerLocation = (location.protocol.indexOf("https") > -1 ? 'wss://' : 'ws://') + window.location.host + '/ws';

let messageQueue = [];
let connectTimeout = null;
let pingTimeout = null;
let websock = null;

let pingIntervalId = null;
let reconnectTimer = null;
let isConnecting = false;

function scheduleReconnect(delayMs = 5000) {
  // If a reconnect is already scheduled, do nothing.
  if (reconnectTimer) return;

  reconnectTimer = setTimeout(() => {
    reconnectTimer = null;
    startWebsock();
  }, delayMs);
}

function cleanupSocketAndTimers() {
  clearTimeout(connectTimeout);
  connectTimeout = null;

  clearTimeout(pingTimeout);
  pingTimeout = null;

  clearInterval(pingIntervalId);
  pingIntervalId = null;

  // Close the socket safely
  try {
    if (websock != null && (websock.readyState === WebSocket.CONNECTING || websock.readyState === WebSocket.OPEN)) {
      websock.close();
    }
  } catch (e) { }

  websock = null;
}

function startWebsock() {
  // Guard: if already connecting, don't start another attempt
  if (isConnecting) return;
  isConnecting = true;

  messageQueue = [];
  cleanupSocketAndTimers();

  websock = new WebSocket(websocketServerLocation);

  const startTime = Date.now();
  const MAX_WAIT_MS = 5000;
  const CHECK_INTERVAL_MS = 100;

  const readyStateCheck = setInterval(() => {
    if (!websock) {
      if (debug) console.log("no webscok");
      clearInterval(readyStateCheck);
      isConnecting = false;
      return;
    }

    // If OPEN: attach handlers and finish
    if (websock.readyState === WebSocket.OPEN) {
      if (debug) console.log("websock OPEN");
      clearInterval(readyStateCheck);
      attachWebSocketHandlers();
      isConnecting = false;
      secureCredentials.init().catch(err => {
        if (debug) console.error('[SECURE] Initialization failed:', err);
      });
      return;
    }
    else {
      if (debug) console.log("websock not OPEN");

    }

    // If socket already CLOSED/CLOSING: stop and retry
    if (websock.readyState === WebSocket.CLOSING || websock.readyState === WebSocket.CLOSED) {
      if (debug) console.log("websock CLOSING ||  CLOSED");
      clearInterval(readyStateCheck);
      isConnecting = false;
      scheduleReconnect(5000);
      return;
    }

    // Timeout exceeded: abort and retry in 5s
    if (Date.now() - startTime >= MAX_WAIT_MS) {
      clearInterval(readyStateCheck);

      if (debug) console.log("websock open timeout, retrying in 5s");

      cleanupSocketAndTimers();
      isConnecting = false;
      scheduleReconnect(5000);
    }
  }, CHECK_INTERVAL_MS);
}

function attachWebSocketHandlers() {
  websock.addEventListener("open", (event) => {
    if (debug) console.log('websock open');
    clearTimeout(connectTimeout);
  });

  websock.addEventListener("message", (event) => {
    "pong" == event.data ? (clearTimeout(pingTimeout), pingTimeout = null) : messageQueue.push(event.data);
  });

  websock.addEventListener("close", () => {
    if (debug) console.log("websock close");

    document.getElementById("layout").style.opacity = 0.3;
    document.getElementById("loader").style.display = "block";

    scheduleReconnect(1000);
  });

  websock.addEventListener("error", (event) => {
    if (debug) console.log("websock error", event);
    scheduleReconnect(1000);
  });

  document.getElementById("layout").style.opacity = 1;
  document.getElementById("loader").style.display = "none";
  if (!wizardActive) {
    var savedPage = sessionStorage.getItem('currentPage');
    var page = savedPage || lastPageReq || 'index';
    update_page(page);
    var menuItem = $q('a[href="' + page + '"]');
    if (menuItem) {
      $qa('li.pure-menu-item').forEach(function (el) { el.classList.remove('pure-menu-selected'); });
      menuItem.parentElement.classList.add('pure-menu-selected');
    }
  }
  getSettings('syssetup');

  if (!pingIntervalId) {
    pingIntervalId = setInterval(() => {
      if (!websock || websock.readyState !== WebSocket.OPEN) return;
      if (pingTimeout) return;

      pingTimeout = setTimeout(() => {
        if (debug) console.log("websock ping timeout");
        cleanupSocketAndTimers();
        scheduleReconnect(0);
      }, 6e4);

      websock_send("ping");
    }, 5.5e4);
  }
}

function websock_send(message) {
  if (!websock || websock.readyState !== WebSocket.OPEN) {
    if (debug) console.log("websock.readyState != open");
    return;
  }
  if (debug) console.log(message);
  websock.send(message);
}

/**
 * SECURITY LAYER 2: AES-256-CTR Encryption (Pure JavaScript - HTTP compatible)
 *
 * Works WITHOUT Web Crypto API - compatible with plain HTTP access.
 * Uses session key exchange + AES-256-CTR encryption.
 *
 * Security note: On HTTP, the session key exchange is visible to network observers.
 * This provides protection against:
 * - Credentials appearing in plaintext in logs/debug output
 * - Casual inspection of WebSocket traffic
 * - Simple replay attacks (random IV per message)
 *
 * For stronger security, use HTTPS.
 */

// Minimal AES-256 implementation (pure JavaScript, no dependencies)
const AES256 = (function () {
  // AES S-box
  const SBOX = new Uint8Array([
    0x63, 0x7c, 0x77, 0x7b, 0xf2, 0x6b, 0x6f, 0xc5, 0x30, 0x01, 0x67, 0x2b, 0xfe, 0xd7, 0xab, 0x76,
    0xca, 0x82, 0xc9, 0x7d, 0xfa, 0x59, 0x47, 0xf0, 0xad, 0xd4, 0xa2, 0xaf, 0x9c, 0xa4, 0x72, 0xc0,
    0xb7, 0xfd, 0x93, 0x26, 0x36, 0x3f, 0xf7, 0xcc, 0x34, 0xa5, 0xe5, 0xf1, 0x71, 0xd8, 0x31, 0x15,
    0x04, 0xc7, 0x23, 0xc3, 0x18, 0x96, 0x05, 0x9a, 0x07, 0x12, 0x80, 0xe2, 0xeb, 0x27, 0xb2, 0x75,
    0x09, 0x83, 0x2c, 0x1a, 0x1b, 0x6e, 0x5a, 0xa0, 0x52, 0x3b, 0xd6, 0xb3, 0x29, 0xe3, 0x2f, 0x84,
    0x53, 0xd1, 0x00, 0xed, 0x20, 0xfc, 0xb1, 0x5b, 0x6a, 0xcb, 0xbe, 0x39, 0x4a, 0x4c, 0x58, 0xcf,
    0xd0, 0xef, 0xaa, 0xfb, 0x43, 0x4d, 0x33, 0x85, 0x45, 0xf9, 0x02, 0x7f, 0x50, 0x3c, 0x9f, 0xa8,
    0x51, 0xa3, 0x40, 0x8f, 0x92, 0x9d, 0x38, 0xf5, 0xbc, 0xb6, 0xda, 0x21, 0x10, 0xff, 0xf3, 0xd2,
    0xcd, 0x0c, 0x13, 0xec, 0x5f, 0x97, 0x44, 0x17, 0xc4, 0xa7, 0x7e, 0x3d, 0x64, 0x5d, 0x19, 0x73,
    0x60, 0x81, 0x4f, 0xdc, 0x22, 0x2a, 0x90, 0x88, 0x46, 0xee, 0xb8, 0x14, 0xde, 0x5e, 0x0b, 0xdb,
    0xe0, 0x32, 0x3a, 0x0a, 0x49, 0x06, 0x24, 0x5c, 0xc2, 0xd3, 0xac, 0x62, 0x91, 0x95, 0xe4, 0x79,
    0xe7, 0xc8, 0x37, 0x6d, 0x8d, 0xd5, 0x4e, 0xa9, 0x6c, 0x56, 0xf4, 0xea, 0x65, 0x7a, 0xae, 0x08,
    0xba, 0x78, 0x25, 0x2e, 0x1c, 0xa6, 0xb4, 0xc6, 0xe8, 0xdd, 0x74, 0x1f, 0x4b, 0xbd, 0x8b, 0x8a,
    0x70, 0x3e, 0xb5, 0x66, 0x48, 0x03, 0xf6, 0x0e, 0x61, 0x35, 0x57, 0xb9, 0x86, 0xc1, 0x1d, 0x9e,
    0xe1, 0xf8, 0x98, 0x11, 0x69, 0xd9, 0x8e, 0x94, 0x9b, 0x1e, 0x87, 0xe9, 0xce, 0x55, 0x28, 0xdf,
    0x8c, 0xa1, 0x89, 0x0d, 0xbf, 0xe6, 0x42, 0x68, 0x41, 0x99, 0x2d, 0x0f, 0xb0, 0x54, 0xbb, 0x16
  ]);

  // Rcon for key expansion
  const RCON = new Uint8Array([0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80, 0x1b, 0x36]);

  // Galois field multiplication
  function gmul(a, b) {
    let p = 0;
    for (let i = 0; i < 8; i++) {
      if (b & 1) p ^= a;
      const hi = a & 0x80;
      a = (a << 1) & 0xff;
      if (hi) a ^= 0x1b;
      b >>= 1;
    }
    return p;
  }

  // Key expansion for AES-256 (14 rounds, 60 words)
  function expandKey(key) {
    const w = new Uint8Array(240); // 60 * 4 bytes
    w.set(key.slice(0, 32));

    for (let i = 8; i < 60; i++) {
      let t = w.slice((i - 1) * 4, i * 4);
      if (i % 8 === 0) {
        // RotWord + SubWord + Rcon
        t = new Uint8Array([SBOX[t[1]], SBOX[t[2]], SBOX[t[3]], SBOX[t[0]]]);
        t[0] ^= RCON[(i / 8) - 1];
      } else if (i % 8 === 4) {
        t = new Uint8Array([SBOX[t[0]], SBOX[t[1]], SBOX[t[2]], SBOX[t[3]]]);
      }
      for (let j = 0; j < 4; j++) {
        w[i * 4 + j] = w[(i - 8) * 4 + j] ^ t[j];
      }
    }
    return w;
  }

  // AES block encryption (single 16-byte block)
  function encryptBlock(block, expandedKey) {
    const s = new Uint8Array(block);

    // Initial round key addition
    for (let i = 0; i < 16; i++) s[i] ^= expandedKey[i];

    // 14 rounds for AES-256
    for (let round = 1; round <= 14; round++) {
      // SubBytes
      for (let i = 0; i < 16; i++) s[i] = SBOX[s[i]];

      // ShiftRows
      let t = s[1]; s[1] = s[5]; s[5] = s[9]; s[9] = s[13]; s[13] = t;
      t = s[2]; s[2] = s[10]; s[10] = t; t = s[6]; s[6] = s[14]; s[14] = t;
      t = s[15]; s[15] = s[11]; s[11] = s[7]; s[7] = s[3]; s[3] = t;

      // MixColumns (skip in final round)
      if (round < 14) {
        for (let c = 0; c < 4; c++) {
          const i = c * 4;
          const a = [s[i], s[i + 1], s[i + 2], s[i + 3]];
          s[i] = gmul(a[0], 2) ^ gmul(a[1], 3) ^ a[2] ^ a[3];
          s[i + 1] = a[0] ^ gmul(a[1], 2) ^ gmul(a[2], 3) ^ a[3];
          s[i + 2] = a[0] ^ a[1] ^ gmul(a[2], 2) ^ gmul(a[3], 3);
          s[i + 3] = gmul(a[0], 3) ^ a[1] ^ a[2] ^ gmul(a[3], 2);
        }
      }

      // AddRoundKey
      const rk = round * 16;
      for (let i = 0; i < 16; i++) s[i] ^= expandedKey[rk + i];
    }

    return s;
  }

  // AES-CTR mode encryption
  function ctr(key, nonce, data) {
    const expandedKey = expandKey(key);
    const result = new Uint8Array(data.length);
    const counter = new Uint8Array(16);
    counter.set(nonce.slice(0, 12)); // 12-byte nonce + 4-byte counter

    for (let offset = 0; offset < data.length; offset += 16) {
      const keystream = encryptBlock(counter, expandedKey);
      const blockLen = Math.min(16, data.length - offset);

      for (let i = 0; i < blockLen; i++) {
        result[offset + i] = data[offset + i] ^ keystream[i];
      }

      // Increment counter (big-endian)
      for (let i = 15; i >= 12; i--) {
        if (++counter[i] !== 0) break;
      }
    }

    return result;
  }

  return { encrypt: ctr, decrypt: ctr }; // CTR mode: encrypt = decrypt
})();

class SecureCredentialManager {
  constructor() {
    this.sessionKey = null;
    this.isReady = false;
    this.initPromise = null;
    this.keyExchangeCallback = null;
  }

  async init() {
    if (this.initPromise) return this.initPromise;

    this.initPromise = (async () => {
      try {
        if (debug) console.log('[SECURE] Requesting session key...');

        // Request session key from device
        const sessionKeyB64 = await this.requestSessionKey();
        this.sessionKey = this.base64ToBytes(sessionKeyB64);

        if (this.sessionKey.length !== 32) {
          throw new Error('Invalid session key length');
        }

        this.isReady = true;
        if (debug) console.log('[SECURE] Session established (AES-256-CTR)');

      } catch (error) {
        if (debug) console.error('[SECURE] Init failed:', error.message);
        if (debug) console.warn('[SECURE] Falling back to Layer 1 (password masking only)');
        this.isReady = false;
      }
    })();

    return this.initPromise;
  }

  requestSessionKey() {
    return new Promise((resolve, reject) => {
      const timeout = setTimeout(() => {
        this.keyExchangeCallback = null;
        reject(new Error('Timeout waiting for session key'));
      }, 5000);

      this.keyExchangeCallback = (data) => {
        clearTimeout(timeout);
        this.keyExchangeCallback = null;
        if (data.session_key) {
          resolve(data.session_key);
        } else {
          reject(new Error('Invalid session key response'));
        }
      };

      websock_send(JSON.stringify({ command: 'get_session_key' }));
    });
  }

  // Called by processMessage for session key response
  handleKeyExchangeResponse(data) {
    if (data.session_key && this.keyExchangeCallback) {
      this.keyExchangeCallback(data);
    }
  }

  // Generate random bytes (works without crypto.getRandomValues)
  getRandomBytes(length) {
    // Try Web Crypto first (works in most contexts)
    if (window.crypto && window.crypto.getRandomValues) {
      return window.crypto.getRandomValues(new Uint8Array(length));
    }
    // Fallback: Math.random (less secure but works everywhere)
    const bytes = new Uint8Array(length);
    for (let i = 0; i < length; i++) {
      bytes[i] = Math.floor(Math.random() * 256);
    }
    return bytes;
  }

  // Encrypt using AES-256-CTR (pure JavaScript)
  encryptCredential(plaintext) {
    if (!this.isReady || !this.sessionKey) {
      if (debug) console.warn('[SECURE] Encryption not available');
      return { encrypted: false };
    }

    try {
      // Generate random 12-byte nonce
      const nonce = this.getRandomBytes(12);
      const plaintextBytes = new TextEncoder().encode(plaintext);

      // Encrypt with AES-256-CTR
      const ciphertext = AES256.encrypt(this.sessionKey, nonce, plaintextBytes);

      return {
        encrypted: true,
        ciphertext: this.bytesToBase64(ciphertext),
        nonce: this.bytesToBase64(nonce)
      };

    } catch (error) {
      if (debug) console.error('[SECURE] Encryption failed:', error);
      return { encrypted: false };
    }
  }

  getEncryptedField(password) {
    if (!password || password === '********' || password === '') {
      return null;
    }

    const encrypted = this.encryptCredential(password);
    if (!encrypted.encrypted) {
      return null;
    }

    return { ct: encrypted.ciphertext, nonce: encrypted.nonce };
  }

  // Utility: bytes to base64
  bytesToBase64(bytes) {
    let binary = '';
    for (let i = 0; i < bytes.length; i++) {
      binary += String.fromCharCode(bytes[i]);
    }
    return btoa(binary);
  }

  // Utility: base64 to bytes
  base64ToBytes(base64) {
    const binary = atob(base64);
    const bytes = new Uint8Array(binary.length);
    for (let i = 0; i < binary.length; i++) {
      bytes[i] = binary.charCodeAt(i);
    }
    return bytes;
  }
}

// Initialize secure credential manager
const secureCredentials = new SecureCredentialManager();

// DOM helper functions (jQuery replacement)
function $id(id) { return document.getElementById(id); }
function $qa(sel) { return document.querySelectorAll(sel); }
function $q(sel) { return document.querySelector(sel); }
function $val(id) { var el = document.getElementById(id); return el ? el.value : undefined; }

var domReady = false;

if (document.readyState === "loading") {
  document.addEventListener("DOMContentLoaded", function () {
    domReady = true;
    if (debug) console.info("DOM loaded");
  });
} else {
  domReady = true;
  if (debug) console.info("DOM loaded");
}

// Execute <script> tags after insertAdjacentHTML (which doesn't run them)
function execScripts(container) {
  container.querySelectorAll('script').forEach(function (old) {
    var s = document.createElement('script');
    s.textContent = old.textContent;
    old.parentNode.replaceChild(s, old);
  });
}

(async function processMessages() {
  while (messageQueue.length > 0) {
    if (!domReady) break;
    const message = messageQueue.shift();
    processMessage(message);
  }
  await new Promise(resolve => setTimeout(resolve, 0));
  processMessages();
})();

const messageHandlers = {
  bind_result: function (f) {
    if (typeof wizardOnBindResult === 'function') wizardOnBindResult(f.bind_result);
  },
  session_key: function (f) {
    secureCredentials.handleKeyExchangeResponse(f);
  },
  wifisettings: function (f) {
    processElements(f.wifisettings);
    wifiSavedSsid = f.wifisettings.ssid || '';
    wifiMarkSelected();
  },
  logsettings: function (f) {
    var x = f.logsettings;
    processElements(x);
    var rfo = $id('rflog_outer');
    if (rfo && x.rfloglevel > 0) rfo.classList.remove('hidden');
  },
  wifistat: function (f) {
    // Map WiFi status codes to user-friendly text
    var statusMap = {
      'WL_CONNECTED': 'Connected',
      'WL_DISCONNECTED': 'Disconnected',
      'WL_IDLE_STATUS': 'Idle',
      'WL_NO_SSID_AVAIL': 'Network not found',
      'WL_CONNECT_FAILED': 'Connection failed',
      'WL_CONNECTION_LOST': 'Connection lost',
      'WL_SCAN_COMPLETED': 'Scan completed'
    };
    if (f.wifistat.wificonnstat && statusMap[f.wifistat.wificonnstat]) {
      f.wifistat.wificonnstat = statusMap[f.wifistat.wificonnstat];
    }
    wifiConnectCheck(f.wifistat);
    processElements(f.wifistat);
  },
  debuginfo: function (f) {
    processElements(f.debuginfo);
  },
  systemsettings: function (f) {
    var x = f.systemsettings;
    if ('itho_updatefreq' in x) localStorage.setItem('itho_updatefreq', x.itho_updatefreq);
    if (wizardActive) {
      // Preserve all wizard-controlled form fields before processElements overwrites them
      var wizardFields = {};
      var wizardInputIds = ['itho_numvrem', 'itho_updatefreq'];
      wizardInputIds.forEach(function (id) {
        var el = $id(id);
        if (el && el.value !== '') wizardFields[id] = el.value;
      });
      var wizardRadios = ['option-itho_sendjoin', 'option-itho_forcemedium', 'option-itho_pwm2i2c',
        'option-itho_31da', 'option-itho_31d9', 'option-itho_4210'];
      var savedRadios = {};
      wizardRadios.forEach(function (name) {
        var checked = $q('input[name="' + name + '"]:checked');
        if (checked) savedRadios[name] = checked.value;
      });
      processElements(x);
      // Restore wizard-controlled inputs
      Object.keys(wizardFields).forEach(function (id) {
        var el = $id(id);
        if (el) el.value = wizardFields[id];
      });
      Object.keys(savedRadios).forEach(function (name) {
        var el = $q('input[name="' + name + '"][value="' + savedRadios[name] + '"]');
        if (el) el.checked = true;
      });
      if ("rfInitOK" in x) {
        wizardHasRF = (x.itho_rf_support == 1 && x.rfInitOK == true);
        wizardUpdateIndicators();
      }
      return;
    }
    processElements(x);
    if ("itho_rf_support" in x) {
      if (x.itho_rf_support == 1 && x.rfInitOK == false) {
        if (confirm("For changes to take effect click 'Ok' to reboot")) {
          var main = $id('main');
          main.innerHTML = '';
          main.insertAdjacentHTML('beforeend', "<br><br><br><br>");
          main.insertAdjacentHTML('beforeend', html_reboot_script);
          execScripts(main);
          websock_send('{"reboot":true}');
        }
      }
      if ("itho_control_interface" in x) {
        localStorage.setItem("itho_control_interface", x.itho_control_interface);
      }
      if ("itho_rf_co2_remote_idx" in x) {
        localStorage.setItem("itho_rf_co2_remote_idx", x.itho_rf_co2_remote_idx);
      }
      var rfsm = $id('rfsettingsmenu');
      if (rfsm) rfsm.classList.toggle('hidden', !(typeof hw_revision !== 'undefined' && (hw_revision == "2" || hw_revision.startsWith('NON-CVE '))));
      var km = $id('kwhmenu');
      if (km && 'itho_rf_kwh' in x) km.classList.toggle('hidden', !(x.itho_rf_support == 1 && x.rfInitOK == true && x.itho_rf_kwh == 1));
      var cm = $id('co2menu');
      if (cm && 'co2ctl_menu' in x) cm.classList.toggle('hidden', !x.co2ctl_menu);
      var hm = $id('hummenu');
      if (hm && 'humctl_menu' in x) hm.classList.toggle('hidden', !x.humctl_menu);
      if (x.itho_rf_support == 1 && x.rfInitOK == true) {
        $id('remotemenu').classList.remove('hidden');
        $id('rfstatusmenu').classList.remove('hidden');
        var rfMqttRow = $id('rfstatus_mqtt_row');
        if (rfMqttRow) rfMqttRow.style.display = '';
      } else {
        $id('remotemenu').classList.add('hidden');
        $id('rfstatusmenu').classList.add('hidden');
      }
    }
    if (x.mqtt_ha_active == 1) $id('hadiscmenu').classList.remove('hidden');
    else $id('hadiscmenu').classList.add('hidden');
    if ("i2cmenu" in x) {
      $id('i2cmenu').classList.toggle('hidden', x.i2cmenu != 1);
      var i2cds = $id('i2cdebug_status');
      if (i2cds) i2cds.textContent = x.i2cmenu == 1 ? "on" : "off";
    }
    if ("i2c_sniffer" in x) {
      var i2css = $id('i2csniffer_status');
      if (i2css) i2css.textContent = x.i2c_sniffer == 1 ? "on" : "off";
    }
    if ("itho_rf_standalone" in x) {
      var standalone = x.itho_rf_standalone == 1;
      var vm = $id('vremotemenu'); if (vm) vm.classList.toggle('hidden', standalone);
      var im = $id('ithomenu'); if (im) im.classList.toggle('hidden', standalone);
      var sm = $id('statusmenu'); if (sm) sm.classList.toggle('hidden', standalone);
      var i2m = $id('i2cmenu'); if (i2m && standalone) i2m.classList.add('hidden');
    }
    var rfco2Section = $id('rfco2_periodic_section');
    if (rfco2Section) {
      if (x.itho_control_interface == 1) {
        rfco2Section.classList.remove('hidden');
        // The dropdown's option list is built async from the ithoremotes
        // payload, so processElements above can't pre-select the persisted
        // idx — its target option doesn't exist yet. Stash the desired idx
        // on the element so populateRfco2RemoteDropdown can apply it once
        // the options exist.
        if ("itho_rf_co2_remote_idx" in x) {
          var sel = $id('itho_rf_co2_remote_idx');
          if (sel) sel.dataset.desiredIdx = String(x.itho_rf_co2_remote_idx);
        }
        if (cachedRemotes) populateRfco2RemoteDropdown();
        else getSettings('ithoremotes');
      } else {
        rfco2Section.classList.add('hidden');
      }
    }
    var sjSel = $id('itho_sendjoin_idx');
    if (sjSel && "itho_numvrem" in x) {
      var sjNum = $id('itho_numvrem');
      var fillSendJoin = function (idx) {
        var n = Math.max(1, parseInt(sjNum && sjNum.value ? sjNum.value : x.itho_numvrem) || 1);
        sjSel.innerHTML = '';
        for (var i = 0; i < n; i++) sjSel.insertAdjacentHTML('beforeend', '<option value="' + i + '">' + i + '</option>');
        sjSel.value = String(idx < n ? idx : 0);
      };
      fillSendJoin(parseInt(x.itho_sendjoin_idx) || 0);
      if (sjNum) sjNum.oninput = function () { fillSendJoin(parseInt(sjSel.value) || 0); };
    }
    // RF status-poll remote dropdown (always visible). Same async pattern as
    // the CO2 dropdown: stash the persisted idx so populate can select it once
    // the ithoremotes payload has built the option list.
    var spSel = $id('itho_rf_status_poll_idx');
    if (spSel) {
      if ("itho_rf_status_poll_idx" in x) spSel.dataset.desiredIdx = String(x.itho_rf_status_poll_idx);
      if (cachedRemotes) populateStatusPollRemoteDropdown();
      else getSettings('ithoremotes');
    }
    var fpSel = $id('itho_rf_filter_poll_idx');
    if (fpSel) {
      if ("itho_rf_filter_poll_idx" in x) fpSel.dataset.desiredIdx = String(x.itho_rf_filter_poll_idx);
      if (cachedRemotes) populateFilterPollRemoteDropdown();
      else getSettings('ithoremotes');
    }
  },
  spiderdiscovery: function (f) {
    var el = $id('spider_disc_status');
    if (!el) return;
    var d = f.spiderdiscovery || {};
    var msg = {
      idle: '',
      wait_setpoint: 'Set the Spider to ' + d.target + ' \u00B0C now and leave it there. Most Spiders are found within a minute or two, some take up to 15 minutes.',
      wait_heater: 'Spider ' + d.spider + ' found. Listening for its heater (up to 12 minutes)...',
      done: 'Done: Spider ' + d.spider + ' controls heater ' + d.heater + ' (RF device slot ' + d.slot + '). Set the Spider back to your normal temperature, on the Spider or in the table below.',
      done_zone_set: 'Done: Spider ' + d.spider + ' is bound to zone controller ' + d.heater + ' (for example an AutoTemp) and was added as RF device slot ' + d.slot + '. A new setpoint is sent to the zone controller; if the Spider overrules it, use Bind as gateway instead. Set the Spider back to your normal temperature.',
      done_zone: 'Done: Spider ' + d.spider + ' is bound to zone controller ' + d.heater + ' (for example an AutoTemp) and was added as RF device slot ' + d.slot + '. Its values can be read, but its zone is unknown, so the setpoint cannot be set this way; use Bind as gateway if the Spider offers it. Set the Spider back to your normal temperature.',
      timeout: 'Timed out without a result. Start again.',
      cancelled: 'Cancelled.',
      noslot: 'Spider found, but there is no free RF device slot.',
      gw_wait: 'Put the Spider in pairing mode now (up to 3 minutes)...',
      gw_timeout: 'No Spider pairing request received. Press Bind as gateway and try again.',
      done_gateway: 'Done: Spider ' + d.spider + ' is bound to the add-on as its gateway (RF device slot ' + d.slot + '). It takes a new setpoint at its next request, or at once when you touch its display.'
    };
    el.textContent = msg[d.state] !== undefined ? msg[d.state] : d.state;
    if ((d.state || '').startsWith('done')) getSettings('ithoremotes');
  },
  spidersetpoint: function (f) {
    var r = (f.spidersetpoint || {}).result;
    if (r && r !== 'ok') alert('Setpoint not sent: ' + r);
  },
  remotes: function (f) {
    // Cache + drive the RF CO2 dropdown regardless of which page we're on:
    // a `getSettings('ithoremotes')` triggered by the system settings page
    // must still populate the dropdown even though there's no RemotesTable.
    cachedRemotes = f.remotes;
    updateSpiderTable(f.remotes);
    if ($id('itho_rf_co2_remote_idx')) populateRfco2RemoteDropdown();
    if ($id('itho_rf_status_poll_idx')) populateStatusPollRemoteDropdown();
    if ($id('itho_rf_filter_poll_idx')) populateFilterPollRemoteDropdown();
    var tbl = $id('RemotesTable');
    if (!tbl) return;
    if (tbl.querySelector('tbody tr') && !remotesRefreshNeeded) {
      updateRemoteCapabilities(f.remotes);
    } else {
      tbl.innerHTML = '';
      buildHtmlTableRemotes(tbl, f.remfunc, f.remotes);
      remotesRefreshNeeded = false;
      // Auto-configure RF remote after table is built in standalone wizard
      if (wizardActive && wizardRfStandalone && wizardHasRF) {
        setTimeout(function() { wizardAutoConfigRFRemote(); }, 100);
      }
    }
    if (wizardActive && wizardDeviceCategory === 'hru250_300') {
      wizardAutoConfigRFRemote();
    }
  },
  vremotes: function (f) {
    var tbl = $id('vremotesTable');
    if (!tbl) return;
    tbl.innerHTML = '';
    buildHtmlTableRemotes(tbl, f.remfunc, f.vremotes);
  },
  ithostatusinfo: function (f) {
    var x = f.ithostatusinfo;
    var st = $id('StatusTable');
    if (st) st.innerHTML = '';
    if (f.target == "hadisc") {
      var haForm = $id('HADiscForm');
      if (!haForm) return;
      if (f.itho_status_ready) {
        current_status_count = f.count;
        status_items_loaded = true;
        haForm.classList.remove('hidden');
        $id('save_update_had').classList.remove('hidden');
        buildHtmlHADiscTable(x);
        if (f.rfdevices) buildRFDevicesUI(f.rfdevices);
        if (f.vrdevices) buildVirtualRemotesUI(f.vrdevices);
      }
      else {
        $id('ithostatusrdy').innerHTML = "Itho status items not (completely) loaded yet:<br><br><div id='iis'></div><br><br>Reload to try again or disable I2C commands (menu System Settings) which might be unsupported for your device.<br><br><button id='hadreload' class='pure-button pure-button-primary'>Reload</button><br>";
        $id('ithostatusrdy').classList.remove('hidden');
        haForm.classList.add('hidden');
        $id('save_update_had').classList.add('hidden');
        showItho(f.iis);
      }
    }
    else {
      if (st) buildHtmlStatusTable(st, x);
      // Autotemp "Rooms" page shows the live room and valve values
      if (typeof atShowStatus === 'function' && $id('atDraw')) atShowStatus(x);
      if ($id('wpudash') && typeof wpudashUpdate === 'function') wpudashUpdate(x);
      if ($id('dfdash') && typeof dfShowStatus === 'function') dfShowStatus(x);
      if ($id('hrudash') && location.hash !== '#hrudemo' && !hruRfData) hruShowStatus(x);
    }
    // Wizard: detect CO2 sensor for CVE-Silent
    if (wizardActive && wizardDevType === 'CVE-Silent') {
      if ('co2level_ppm' in x && x.co2level_ppm > 0) {
        var det = $id('wiz-co2-detected');
        if (det) det.style.display = '';
      }
    }
  },
  rfstatusinfo: function (f) {
    var x = f.rfstatusinfo;
    var sel = $id('rfStatusSource');
    if (sel && x.sources) {
      var prev = sel.value;
      x.sources.forEach(function (s) {
        var opt = sel.querySelector('option[value="' + s.index + '"]');
        if (!opt) {
          opt = document.createElement('option');
          opt.value = s.index;
          sel.appendChild(opt);
        }
        var cfg = (typeof rfSourcesData !== 'undefined') ? rfSourcesData.find(function (c) { return c.index == s.index; }) : null;
        opt.textContent = (cfg && cfg.tracked) ? ((cfg.name || s.id) + ' *') : s.id;
      });
      if (sel.querySelector('option[value="' + prev + '"]')) sel.value = prev;
      if (sel.value == '-1' && x.sources.length > 0) {
        sel.value = x.sources[0].index;
      }
    }
    var lsEl = $id('rfLastSeen');
    if (lsEl && x.sources && x.selectedSource !== undefined) {
      var src = x.sources.find(function (s) { return s.index == x.selectedSource; });
      if (src && src.lastSeen > 0) lsEl.textContent = new Date(src.lastSeen * 1000).toLocaleString();
      else lsEl.textContent = '-';
    }
    var st = $id('RFStatusTable');
    if (st) {
      if (x.data && Object.keys(x.data).length > 0) { st.innerHTML = ''; buildHtmlStatusTable(st, x.data); }
      else if (x.selectedSource !== undefined) { st.innerHTML = '<tr><td style="padding:1em;">Waiting for data from selected source device...</td></tr>'; }
    }
  },
  rfstatustracked: function (f) {
    // landing page: the first tracked source that reports the values of a heat recovery unit
    var found = null;
    ((f.rfstatustracked || {}).sources || []).some(function (s) { found = hruFromRf(s.data); return !!found; });
    if (location.hash === '#hrudemo') return;
    if (!found) {
      // tracked sources without values yet (after a restart): look again later while the landing page is open
      clearTimeout(hruRfRetry);
      if (!hruRfData && ((f.rfstatustracked || {}).sources || []).length > 0)
        hruRfRetry = setTimeout(function () { if ($id('sliderdiv') && !$id('hrudash')) websock_send('{"rfstatustracked":true}'); }, 30000);
      return;
    }
    hruRfData = found;
    if (showHruDashIfHru()) hruShowStatus(found);
  },
  rfstatusconfig: function (f) {
    var x = f.rfstatusconfig;
    var sel = $id('rfStatusSource');
    if (sel && x.sources) {
      if (typeof rfSourcesData !== 'undefined') rfSourcesData = x.sources;
      if (typeof rfSelectedSource !== 'undefined' && x.selectedSource !== undefined)
        rfSelectedSource = x.selectedSource;
      if (typeof rfTrackedCount !== 'undefined') {
        rfTrackedCount = x.trackedCount || 0;
        rfMaxTracked = x.maxTracked || 20;
      }
      sel.innerHTML = '';
      if (x.sources.length === 0) {
        sel.insertAdjacentHTML('beforeend', '<option value="-1">No devices detected</option>');
      } else {
        x.sources.forEach(function (s) {
          var opt = document.createElement('option');
          opt.value = s.index;
          opt.textContent = s.tracked ? (s.name || s.id) + ' *' : s.id;
          if (s.index == x.selectedSource) opt.selected = true;
          sel.appendChild(opt);
        });
      }
    }
    if (typeof updateTrackCheckbox === 'function') updateTrackCheckbox();
  },
  co2control: function (f) {
    if (typeof co2cRender === 'function' && $id('co2c_sensors')) co2cRender(f.co2control);
  },
  humcontrol: function (f) {
    if (typeof humcRender === 'function' && $id('humc_sensors')) humcRender(f.humcontrol);
  },
  kwhsettings: function (f) {
    if (typeof kwhRender === 'function' && $id('kwh_rows')) kwhRender(f.kwhsettings);
  },
  hadiscsettings: function (f) {
    var el = $id('ithostatusrdy');
    if (!el) return;
    var x = f.hadiscsettings;
    saved_status_count = x.sscnt;
    if ((current_status_count !== saved_status_count) && (saved_status_count > 0)) {
      localStorage.setItem("ithostatus", JSON.stringify(x));
      el.innerHTML = "The stored number of HA Discovery items does not match the current number of detected Itho status items. Activating/deactivating I2C functions can be a source of this discrepancy. Please check if configured items are still correct and click 'Save and update' to update the stored items.<br><button id='hadignore' class='pure-button pure-button-primary'>Ignore and use config</button><button id='hadusenew' class='pure-button pure-button-primary'>Use new config</button>";
      el.classList.remove('hidden');
    }
    else {
      el.classList.add('hidden');
      el.innerHTML = '';
      updateStatusTableFromCompactJson(x);
    }
  },
  i2cdebuglog: function (f) {
    var tbl = $id('I2CLogTable');
    if (!tbl) return;
    tbl.innerHTML = '';
    buildHtmlTablePlain(tbl, f.i2cdebuglog);
  },
  i2csniffer: function (f) {
    var outer = $id('i2clog_outer');
    if (!outer) return;
    outer.classList.remove('hidden');
    $id('i2clog').insertAdjacentHTML('afterbegin', `${new Date().toLocaleString('nl-NL')}: ${f.i2csniffer}<br>`);
  },
  ithodevinfo: function (f) {
    var x = f.ithodevinfo;
    processElements(x);
    localStorage.setItem("itho_setlen", x.itho_setlen);
    localStorage.setItem("itho_devtype", x.itho_devtype);
    if (!wizardActive) {
      // a landing page drawn for the previously stored type is rebuilt when the type turns out different
      var dt = String(x.itho_devtype || '');
      if (($id('atdash') && dt.indexOf('AutoTemp') < 0) || ($id('wpudash') && dt.indexOf('Heatpump') < 0 && !wpudashDemo) ||
        ($id('dfdash') && dt.indexOf('DemandFlow') < 0 && dt.indexOf('QualityFlow') < 0 && location.hash !== '#dfdemo') ||
        ($id('hrudash') && !hruIsHru(dt) && location.hash !== '#hrudemo' && !hruRfData))
        update_page('index');
      else {
        showWpuDashIfHeatpump();
        showDfDashIfDemandFlow();
        showHruDashIfHru();
      }
    }
    localStorage.setItem("itho_mfr", x.itho_mfr);
    localStorage.setItem("itho_deviceid", x.itho_deviceid);
    localStorage.setItem("itho_fwversion", x.itho_fwversion);
    localStorage.setItem("itho_hwversion", x.itho_hwversion);
    if (wizardActive) {
      wizardOnDevInfo(x.itho_devtype, x.itho_mfr, x.itho_deviceid);
    } else {
      showAutotempDashIfAutotemp();
    }
  },
  ithosettings: function (f) {
    var x = f.ithosettings;
    var tbl = $id('SettingsTable');
    if (!tbl) return;
    updateSettingsLocStor(x);

    if (x.Index === 0 && x.update === false) {
      clearSettingsLocStor();
      localStorage.setItem("ihto_settings_complete", "false");
      tbl.innerHTML = '';
      addColumnHeader(x, tbl, true);
      tbl.insertAdjacentHTML('beforeend', '<tbody>');
    }
    if (x.update === false) {
      // a resent request can deliver a row twice
      if (!$id('option-select_ithoset-' + x.Index)) {
        addRowTableIthoSettings(tbl.querySelector('tbody'), x);
      }
    }
    else {
      updateRowTableIthoSettings(x);
    }
    var setlen = localStorage.getItem("itho_setlen");
    if (x.Index < setlen - 1 && x.loop === true && settingIndex == x.Index) {
      settingIndex++;
      websock_send(JSON.stringify({
        ithogetsetting: true,
        index: settingIndex,
        update: x.update
      }));
    }
    if (x.Index === setlen - 1 && x.update === false && x.loop === true) {
      settingIndex = 0;
      settingsRetrieve.phase = 'values';
      websock_send(JSON.stringify({
        ithogetsetting: true,
        index: 0,
        update: true
      }));
    }
    settingsRetrieveProgress(x);
  },
  ithosetresult: function (f) {
    var x = f.ithosetresult;
    if (!$id('SettingsTable')) return;
    if (typeof x.Current === 'number') {
      var upd = { Index: x.Index, Current: x.Current, Minimum: x.Minimum, Maximum: x.Maximum };
      updateSettingsLocStor(upd);
      updateRowTableIthoSettings(upd);
    }
    else {
      ['Current', 'Minimum', 'Maximum'].forEach(function (k) {
        var el = $id(k + '-' + x.Index);
        if (el && el.querySelector('.dot-elastic')) el.innerHTML = '-';
      });
    }
    var txt = settingResultText(x);
    var ok = (x.result === 'confirmed' || x.result === 'unchanged');
    var res = $id('settings_update_result');
    if (res && !restoreJob.active) {
      res.className = ok ? 'setres-ok' : 'setres-err';
      res.textContent = 'Setting ' + x.Index + ': ' + txt;
    }
    restoreJobResult(x, txt, ok);
  },
  wifiscanresult: function (f) {
    wifiScanAdd(f.wifiscanresult);
  },
  wifiscandone: function (f) {
    wifiScanDone(f.wifiscandone);
  },
  systemstat: function (f) {
    var x = f.systemstat;
    uuid = x.uuid;
    // "Heat pump" menu item: only when the firmware reports a heat pump (WPU)
    var wpum = $id('wpumenu');
    if (wpum && 'is_wpu' in x) wpum.classList.toggle('hidden', !x.is_wpu);
    // "Rooms" menu item: only when the firmware reports an Autotemp
    if ('sensor_temp' in x) {
      var stEl = $id('sensor_temp');
      if (stEl) stEl.innerHTML = `Temperature: ${round(x.sensor_temp, 1)}&#8451;`;
    }
    if ('sensor_hum' in x) {
      var shEl = $id('sensor_hum');
      if (shEl) shEl.innerHTML = `Humidity: ${round(x.sensor_hum, 1)}%`;
    }
    // Update demand slider on index page with actual fan demand from 31DA
    if (typeof x.fan_demand !== 'undefined') {
      var ds = $id('rfco2demandslider');
      if (ds && !ds.matches(':active')) { // don't override while user is dragging
        ds.value = x.fan_demand;
        var dl = $id('rfco2demandval');
        if (dl) dl.textContent = x.fan_demand;
      }
    }
    var memBox = $id('memory_box');
    if (memBox) { memBox.style.display = 'block'; memBox.innerHTML = `<p><b>Memory:</b><p><p>free: <b>${x.freemem}</b></p><p>low: <b>${x.memlow}</b></p>`; }
    var mqttEl = $id('mqtt_conn');
    if (mqttEl) {
      var button = returnMqttState(x.mqqtstatus);
      mqttEl.className = `pure-button ${button.button}`;
      mqttEl.textContent = button.state;
    }
    if (wizardActive && wizardMqttInterval) {
      var mqttState = returnMqttState(x.mqqtstatus);
      var statusEl = $id('wiz-mqtt-status');
      if (statusEl) {
        statusEl.textContent = mqttState.state;
        statusEl.className = mqttState.button;
      }
      if (mqttState.state === 'Connected') {
        clearInterval(wizardMqttInterval);
        wizardMqttInterval = null;
        var haEl = $q('input[name="option-mqtt_ha_active"][value="1"]');
        if (haEl) haEl.checked = true;
        wizardUpdateIndicators();
      }
    }
    if (Date.now() - sliderUserInput > 3000) {
      var slider = $id('ithoslider');
      if (slider) slider.value = x.itho;
      var textval = $id('ithotextval');
      if (textval) textval.innerHTML = x.itho;
    }
    if ('itho_low' in x) itho_low = x.itho_low;
    if ('itho_medium' in x) itho_medium = x.itho_medium;
    if ('itho_high' in x) itho_high = x.itho_high;
    updateFanMode(x.fan_info, x.timer_remaining);
    var initstatus = '';
    if (x.ithoinit == -1) {
      initstatus = '<span style="color:#ca3c3c;">init failed - please power cycle the Itho unit -</span>';
    }
    else if (x.ithoinit == -2) {
      initstatus = '<span style="color:#ca3c3c;">i2c bus stuck - please power cycle the Itho unit -</span>';
    }
    else if (x.ithoinit == 1) {
      initstatus = '<span style="color:#1cb841;">connected</span>';
    }
    else if (x.ithoinit == 0) {
      initstatus = '<span style="color:#777;">setting up i2c connection</span>';
    }
    else {
      initstatus = 'unknown status';
    }
    var initEl = $id('ithoinit');
    if (initEl) initEl.innerHTML = initstatus;
    if ('sensor' in x) sensor = x.sensor;
    var llmEl = $id('itho_llm');
    if (llmEl) {
      if (x.itho_llm > 0) {
        llmEl.className = "pure-button button-success";
        llmEl.textContent = `On ${x.itho_llm}`;
        remotesRefreshNeeded = true;
      }
      else {
        llmEl.className = "pure-button button-secondary";
        llmEl.textContent = "Off";
      }
    }
    var copyEl = $id('itho_copyid_vremote');
    if (copyEl) {
      if (x.copy_id > 0) {
        copyEl.className = "pure-button button-success";
        copyEl.textContent = `Press join on the physical remote. Time remaining: ${x.copy_id}`;
      }
      else {
        copyEl.className = "pure-button";
        copyEl.textContent = "Copy ID";
      }
    }
    if ('format' in x) {
      var fmtEl = $id('format');
      if (fmtEl) fmtEl.textContent = x.format ? 'Format filesystem' : 'Format failed';
    }
  },
  remtypeconf: function (f) {
    var x = f.remtypeconf;
    if (hw_revision.startsWith('NON-CVE ') || itho_pwm2i2c == 0) {
      addvRemoteInterface(x.remtype, x.remname);
    }
  },
  roomnames: function (f) {
    if (typeof dfShowNames === 'function') dfShowNames(f.roomnames);
  },
  messagebox: function (f) {
    var x = f.messagebox;
    count += 1;
    resetTimer();
    var mb = $id('message_box');
    if (!mb) return;
    mb.style.display = 'block';
    mb.insertAdjacentHTML('beforeend', `<p class='messageP' id='mbox_p${count}'>Message: ${x.message}</p>`);
    removeAfter5secs(count);
  },
  rflog: function (f) {
    var rfo = $id('rflog_outer');
    var rfl = $id('rflog');
    if (!rfo || !rfl) return;
    rfo.classList.remove('hidden');
    rfl.insertAdjacentHTML('afterbegin', `${new Date().toLocaleString('nl-NL')}: ${f.rflog.message}<br>`);
  },
  ota: function (f) {
    var x = f.ota;
    var el = $id('updateprg');
    if (!el) return;
    el.innerHTML = `Firmware update progress: ${x.percent}%`;
    moveBar(x.percent, "updateBar");
  },
  wpufaultsettings: function (f) {
    if (typeof wpuShowFaultSettings === 'function') wpuShowFaultSettings(f.wpufaultsettings);
  },
  autotemprooms: function (f) {
    if (typeof atShowRooms === 'function') atShowRooms(f.autotemprooms);
  },
  wpufaults: function (f) {
    if (typeof wpuShowFaults === 'function') wpuShowFaults(f.wpufaults);
    if ($id('wpd-fault') && typeof wpudashFaults === 'function') wpudashFaults(f.wpufaults);
  },
  sysmessage: function (f) {
    var x = f.sysmessage;
    var el = $id(x.id);
    if (el) el.textContent = x.message;
  }
};

function processMessage(message) {
  if (debug) console.log(message);
  let f;
  try {
    f = JSON.parse(decodeURIComponent(message));
  } catch (error) {
    f = JSON.parse(message);
  }

  try {
    for (var key in messageHandlers) {
      if (key in f) {
        messageHandlers[key](f);
        return;
      }
    }
    processElements(f);
  } catch (error) {
    console.error('Error processing message:', error);
  }
}

function initButton() {
  document.getElementById("command-button").addEventListener("click", sendCommand)
}
function trapKeyPress() {
  document.getElementById("command-text").addEventListener("keypress", (e => {
    "Enter" === e.code && (e.preventDefault(), document.getElementById("command-button").click())
  })),
    document.addEventListener("keydown", (e => {
      document.activeElement && "command-text" === document.activeElement.id && ("ArrowUp" === e.code ? (commandHistoryIdx--, commandHistoryIdx < 0 && (commandHistoryIdx = commandHistory.length > 0 ? commandHistory.length - 1 : 0), commandHistoryIdx >= 0 && commandHistoryIdx < commandHistory.length && (document.getElementById("command-text").value = commandHistory[commandHistoryIdx])) : "ArrowDown" === e.code && (commandHistoryIdx++, commandHistoryIdx >= commandHistory.length && (commandHistoryIdx = 0), commandHistoryIdx >= 0 && commandHistoryIdx < commandHistory.length && (document.getElementById("command-text").value = commandHistory[commandHistoryIdx])))
    }))
}

function clearSettingsLocStor() {
  let setlen = localStorage.getItem("itho_setlen");
  for (var index = 0; index < setlen; index++) {
    const localStorageKey = 'settingsIndex_' + index;
    let existingData = localStorage.getItem(localStorageKey);
    if (existingData) {
      localStorage.removeItem(localStorageKey);
    }
  }
}

function updateSettingsLocStor(receivedData) {
  let setlen = localStorage.getItem("itho_setlen");
  if (receivedData.hasOwnProperty('Index')) {

    const localStorageKey = 'settingsIndex_' + receivedData.Index;
    let existingData = localStorage.getItem(localStorageKey);

    if (existingData) {
      existingData = JSON.parse(existingData);

      // Update existing data with new values
      for (const key in receivedData) {
        existingData[key] = receivedData[key];
      }

      // Store the updated data in LocalStorage; "complete" is set by settingsRetrieveFinish
      localStorage.setItem(localStorageKey, JSON.stringify(existingData));
    }
    else {
      // If no existing data, store the new data as is
      localStorage.setItem("ihto_settings_complete", "false");
      localStorage.setItem(localStorageKey, JSON.stringify(receivedData));
    }

  }
}
function loadSettingsLocStor() {

  let setlen = localStorage.getItem("itho_setlen");
  if (typeof setlen === 'undefined' || setlen == null) {
    if (debug) console.log("error: loadSettingsLocStor setting length unavailable");
    return;
  }
  for (var index = 0; index < setlen; index++) {
    const localStorageKey = 'settingsIndex_' + index;
    let existingData = localStorage.getItem(localStorageKey);
    if (existingData) {
      existingData = JSON.parse(existingData);

      if (index == 0) {
        var tbl = $id('SettingsTable');
        tbl.innerHTML = '';
        addColumnHeader(existingData, tbl, true);
        tbl.insertAdjacentHTML('beforeend', '<tbody>');
      }
      let current_tmp = existingData.Current;
      let maximum_tmp = existingData.Maximum;
      let minimum_tmp = existingData.Minimum;
      existingData.Current = null;
      existingData.Maximum = null;
      existingData.Minimum = null;
      addRowTableIthoSettings($id('SettingsTable').querySelector('tbody'), existingData);
      existingData.Current = current_tmp;
      existingData.Maximum = maximum_tmp;
      existingData.Minimum = minimum_tmp;
      updateRowTableIthoSettings(existingData);
    }
    else {
      if (debug) console.log("error: no cached setting info for index:" + index);
    }
  }

}

// ---------- Itho settings: complete retrieve, backup file, verified restore ----------
var settingsRetrieve = { active: false, fresh: false, phase: '', failed: [], pending: [], watchdog: null, resends: 0, retryRound: 0 };
var restoreJob = { active: false, plan: [], queue: [], current: null, timer: null, attempts: 0, counts: {} };
var settingsBackupLoaded = null;

function settingsRetrieveReset() {
  if (settingsRetrieve.watchdog) clearTimeout(settingsRetrieve.watchdog);
  settingsRetrieve = { active: false, fresh: false, phase: '', failed: [], pending: [], watchdog: null, resends: 0, retryRound: 0 };
  ['downloadsettingsdiv', 'restoresettingsdiv', 'settings_retrieve_status'].forEach(function (id) {
    var el = $id(id);
    if (el) el.classList.add('hidden');
  });
  var btn = $id('ithoretryfailed');
  if (btn) btn.classList.add('hidden');
}

function settingsRetrieveStatus(text, cls) {
  var div = $id('settings_retrieve_status');
  var span = $id('settings_retrieve_text');
  if (!div || !span) return;
  div.classList.remove('hidden');
  span.className = cls || '';
  span.textContent = text;
}

function settingsRetrieveStart() {
  settingsRetrieveReset();
  var cache = $id('settings_cache_load');
  if (cache) cache.classList.add('hidden');
  settingsRetrieve.active = true;
  settingsRetrieve.phase = 'labels';
  settingIndex = 0;
  settingsRetrieveStatus('Reading settings from the Itho...', 'setres-busy');
  websock_send(JSON.stringify({ ithogetsetting: true, index: 0, update: false }));
  settingsRetrieveArm();
}

function settingsRetrieveArm() {
  if (settingsRetrieve.watchdog) clearTimeout(settingsRetrieve.watchdog);
  settingsRetrieve.watchdog = setTimeout(settingsRetrieveStalled, 5000);
}

// no reply for 5 s: ask again for what we are waiting on
function settingsRetrieveStalled() {
  settingsRetrieve.watchdog = null;
  if (!settingsRetrieve.active) return;
  if (settingsRetrieve.resends >= 5) {
    settingsRetrieve.active = false;
    settingsRetrieveStatus('No answer from the add-on while reading the settings. Check the connection and retry.', 'setres-err');
    var btn = $id('ithoretryfailed');
    if (btn) btn.classList.remove('hidden');
    return;
  }
  settingsRetrieve.resends++;
  if (settingsRetrieve.phase === 'retry') {
    settingsRetrieve.pending.forEach(function (i) { websock_send('{"ithosetrefresh":' + i + '}'); });
  }
  else {
    websock_send(JSON.stringify({ ithogetsetting: true, index: settingIndex, update: settingsRetrieve.phase === 'values' }));
  }
  settingsRetrieveArm();
}

function settingsRetrieveProgress(x) {
  if (!settingsRetrieve.active) return;
  var setlen = parseInt(localStorage.getItem("itho_setlen"), 10);
  if (settingsRetrieve.phase === 'retry') {
    if (x.update === true) {
      settingsRetrieve.pending = settingsRetrieve.pending.filter(function (i) { return i !== x.Index; });
      if (settingsRetrieve.pending.length === 0) {
        settingsRetrieveFinish();
        return;
      }
    }
  }
  else if (settingsRetrieve.phase === 'values' && x.update === true && x.Index === setlen - 1) {
    settingsRetrieveFinish();
    return;
  }
  settingsRetrieveArm();
}

function settingValueOk(v) {
  return typeof v === 'number' && isFinite(v);
}

function settingsFailedIndexes() {
  var failed = [];
  var setlen = parseInt(localStorage.getItem("itho_setlen"), 10);
  if (!setlen) return [-1];
  for (var i = 0; i < setlen; i++) {
    var d = localStorage.getItem('settingsIndex_' + i);
    if (!d) { failed.push(i); continue; }
    d = JSON.parse(d);
    if (!settingValueOk(d.Current) || !settingValueOk(d.Minimum) || !settingValueOk(d.Maximum)) failed.push(i);
  }
  return failed;
}

function settingsRetrieveFinish() {
  if (settingsRetrieve.watchdog) clearTimeout(settingsRetrieve.watchdog);
  settingsRetrieve.watchdog = null;
  settingsRetrieve.failed = settingsFailedIndexes();
  var setlen = localStorage.getItem("itho_setlen");
  if (settingsRetrieve.failed.length === 0) {
    settingsRetrieve.active = false;
    settingsRetrieve.fresh = true;
    localStorage.setItem("ihto_settings_complete", "true");
    localStorage.setItem("uuid", uuid);
    settingsRetrieveStatus('All ' + setlen + ' settings were read from the Itho.', 'setres-ok');
    ['downloadsettingsdiv', 'restoresettingsdiv'].forEach(function (id) {
      var el = $id(id);
      if (el) el.classList.remove('hidden');
    });
    if (settingsBackupLoaded) buildRestoreTable(settingsBackupLoaded);
    return;
  }
  if (settingsRetrieve.retryRound < 3) {
    settingsRetrieve.retryRound++;
    settingsRetrieve.phase = 'retry';
    settingsRetrieve.resends = 0;
    settingsRetrieve.pending = settingsRetrieve.failed.slice();
    settingsRetrieveStatus('Retrying ' + settingsRetrieve.failed.length + ' setting(s) that could not be read (attempt ' + settingsRetrieve.retryRound + ' of 3)...', 'setres-busy');
    settingsRetrieve.failed.forEach(function (i) {
      ['Current', 'Minimum', 'Maximum'].forEach(function (k) {
        var el = $id(k + '-' + i);
        if (el) el.innerHTML = "<div style='margin: auto;' class='dot-elastic'></div>";
      });
      websock_send('{"ithosetrefresh":' + i + '}');
    });
    settingsRetrieveArm();
    return;
  }
  settingsRetrieve.active = false;
  settingsRetrieve.fresh = false;
  settingsRetrieveStatus('Settings ' + settingsRetrieve.failed.join(', ') + ' could not be read from the Itho. A backup needs all settings, retry or check the I2C connection.', 'setres-err');
  var btn = $id('ithoretryfailed');
  if (btn) btn.classList.remove('hidden');
}

function settingsBackupBuild() {
  var setlen = parseInt(localStorage.getItem("itho_setlen"), 10);
  var backup = {
    format: 'nrgitho-settings-backup',
    format_version: 1,
    created: new Date().toISOString(),
    uuid: uuid,
    itho_devtype: localStorage.getItem("itho_devtype"),
    itho_fwversion: localStorage.getItem("itho_fwversion"),
    itho_hwversion: localStorage.getItem("itho_hwversion"),
    itho_setlen: setlen,
    settings: []
  };
  for (var i = 0; i < setlen; i++) {
    var d = localStorage.getItem('settingsIndex_' + i);
    if (!d) return null;
    d = JSON.parse(d);
    if (!settingValueOk(d.Current) || !settingValueOk(d.Minimum) || !settingValueOk(d.Maximum)) return null;
    backup.settings.push({ index: i, description: d.Description, current: d.Current, minimum: d.Minimum, maximum: d.Maximum });
  }
  return backup;
}

// accept the backup format and the older settings.json download (settingsIndex_N keys)
function settingsBackupParse(obj) {
  if (!obj || typeof obj !== 'object') return null;
  var out = { itho_devtype: obj.itho_devtype, itho_fwversion: obj.itho_fwversion, itho_hwversion: obj.itho_hwversion, created: obj.created, settings: [] };
  if (Array.isArray(obj.settings)) {
    obj.settings.forEach(function (s) {
      if (typeof s.index === 'number' && settingValueOk(s.current)) out.settings.push({ index: s.index, description: s.description, current: s.current });
    });
  }
  else {
    Object.keys(obj).forEach(function (k) {
      if (k.indexOf('settingsIndex_') === 0 && obj[k] && settingValueOk(obj[k].Current)) {
        out.settings.push({ index: obj[k].Index, description: obj[k].Description, current: obj[k].Current });
      }
    });
  }
  out.settings.sort(function (a, b) { return a.index - b.index; });
  return out.settings.length ? out : null;
}

function settingsBackupLoad(file) {
  var info = $id('restoreinfo');
  var sel = $id('restoreselectdiv');
  settingsBackupLoaded = null;
  if (sel) sel.classList.add('hidden');
  if (!file) return;
  var reader = new FileReader();
  reader.onload = function (ev) {
    var parsed = null;
    try { parsed = settingsBackupParse(JSON.parse(ev.target.result)); } catch (err) { parsed = null; }
    if (!parsed) {
      if (info) { info.className = 'setres-err'; info.textContent = 'This is not a settings backup file of the add-on.'; }
      return;
    }
    var devtype = localStorage.getItem("itho_devtype");
    if (String(parsed.itho_devtype) !== String(devtype)) {
      if (info) { info.className = 'setres-err'; info.textContent = 'The backup is from a ' + parsed.itho_devtype + ', this Itho is a ' + devtype + '. Restore is not possible.'; }
      return;
    }
    settingsBackupLoaded = parsed;
    buildRestoreTable(parsed);
  };
  reader.readAsText(file);
}

function settingsCurrentByIndex(i) {
  var d = localStorage.getItem('settingsIndex_' + i);
  return d ? JSON.parse(d) : null;
}

function buildRestoreTable(backup) {
  var info = $id('restoreinfo');
  var sel = $id('restoreselectdiv');
  var tbl = $id('RestoreTable');
  if (!info || !sel || !tbl) return;
  var fwNow = localStorage.getItem("itho_fwversion");
  var byLabel = String(backup.itho_fwversion) !== String(fwNow);
  var labels = {};
  var setlen = parseInt(localStorage.getItem("itho_setlen"), 10);
  for (var i = 0; i < setlen; i++) {
    var c = settingsCurrentByIndex(i);
    if (c) labels[c.Description] = i;
  }
  restoreJob.plan = [];
  var skipped = 0;
  backup.settings.forEach(function (s) {
    var idx = s.index;
    var cur = settingsCurrentByIndex(idx);
    if (byLabel || !cur || (s.description && cur.Description !== s.description)) {
      idx = (s.description in labels) ? labels[s.description] : -1;
      cur = idx >= 0 ? settingsCurrentByIndex(idx) : null;
    }
    if (idx < 0 || !cur || !settingValueOk(cur.Current)) { skipped++; return; }
    var same = Math.abs(cur.Current - s.current) < 1e-6;
    // min == max means the Itho gives no range for this setting
    var inRange = (cur.Minimum === cur.Maximum) || (s.current >= cur.Minimum && s.current <= cur.Maximum);
    restoreJob.plan.push({ index: idx, description: cur.Description, backup: s.current, current: cur.Current, minimum: cur.Minimum, maximum: cur.Maximum, same: same, inRange: inRange, status: '' });
  });
  var txt = 'Backup' + (backup.created ? ' of ' + new Date(backup.created).toLocaleString() : '') + ': ' + restoreJob.plan.length + ' settings match this Itho';
  var diff = restoreJob.plan.filter(function (p) { return !p.same; }).length;
  txt += ', ' + diff + ' differ from the current value.';
  if (byLabel) txt += ' The Itho firmware version differs from the backup (' + backup.itho_fwversion + ' vs ' + fwNow + '), settings are matched by name.';
  if (skipped) txt += ' ' + skipped + ' setting(s) of the backup do not exist on this Itho and are skipped.';
  info.className = byLabel ? 'setres-err' : '';
  info.textContent = txt;

  var html = '<thead><tr><th></th><th>Index</th><th>Description</th><th>Backup</th><th>Current</th><th>Min</th><th>Max</th><th>Result</th></tr></thead><tbody>';
  restoreJob.plan.forEach(function (p, n) {
    var cls = p.same ? ' class="restore-same"' : '';
    var dis = p.inRange ? '' : ' disabled';
    var chk = (!p.same && p.inRange) ? ' checked' : '';
    var st = p.inRange ? '' : 'backup value outside the current range, skipped';
    html += '<tr id="restorerow-' + n + '"' + cls + '><td><input type="checkbox" id="restorechk-' + n + '"' + chk + dis + '></td><td>' + p.index + '</td><td>' + p.description + '</td><td>' + p.backup + '</td><td id="restorecur-' + n + '">' + p.current + '</td><td>' + p.minimum + '</td><td>' + p.maximum + '</td><td id="restorest-' + n + '">' + st + '</td></tr>';
  });
  tbl.innerHTML = html + '</tbody>';
  var status = $id('restorestatus');
  if (status) status.textContent = '';
  sel.classList.remove('hidden');
}

function restoreSelect(mode) {
  restoreJob.plan.forEach(function (p, n) {
    var chk = $id('restorechk-' + n);
    if (!chk || chk.disabled) return;
    chk.checked = (mode === 'all') || (mode === 'diff' && !p.same);
  });
}

function settingResultText(x) {
  var map = {
    confirmed: 'confirmed, the Itho reports the new value',
    unchanged: 'unchanged, the Itho already had this value',
    out_of_range: 'value outside the allowed range, not written',
    refused: 'refused, this value would switch off I2C',
    read_failed: 'the setting could not be read',
    write_failed: 'the write was not accepted',
    readback_failed: 'written, but the read-back failed',
    mismatch: 'written, but the Itho reports a different value',
    invalid_index: 'invalid setting index'
  };
  return map[x.result] || ('unknown result ' + x.result);
}

function restoreStart() {
  if (restoreJob.active) return;
  if (!settingsRetrieve.fresh) { alert('Read the settings from the Itho first.'); return; }
  var queue = [];
  restoreJob.plan.forEach(function (p, n) {
    var chk = $id('restorechk-' + n);
    if (chk && chk.checked && !chk.disabled) queue.push(n);
  });
  if (queue.length === 0) { alert('No settings selected.'); return; }
  if (!confirm('Restore ' + queue.length + ' setting(s) on the Itho? Each setting is written and read back.')) return;
  restoreJob.active = true;
  restoreJob.queue = queue;
  restoreJob.total = queue.length;
  restoreJob.attempts = 0;
  restoreJob.counts = { confirmed: 0, unchanged: 0, failed: 0, failedIdx: [] };
  ['restoreselected', 'restoreselectall', 'restoreselectdiff', 'restoreselectnone', 'restorefile'].forEach(function (id) {
    var el = $id(id);
    if (el) el.disabled = true;
  });
  restoreNext();
}

function restoreNext() {
  var status = $id('restorestatus');
  if (restoreJob.queue.length === 0) {
    restoreJob.active = false;
    restoreJob.current = null;
    ['restoreselected', 'restoreselectall', 'restoreselectdiff', 'restoreselectnone', 'restorefile'].forEach(function (id) {
      var el = $id(id);
      if (el) el.disabled = false;
    });
    var c = restoreJob.counts;
    if (status) {
      status.className = c.failed ? 'setres-err' : 'setres-ok';
      status.textContent = 'Restore finished: ' + c.confirmed + ' confirmed, ' + c.unchanged + ' unchanged, ' + c.failed + ' failed' + (c.failed ? ' (index ' + c.failedIdx.join(', ') + ')' : '') + '.';
    }
    return;
  }
  var n = restoreJob.queue[0];
  var p = restoreJob.plan[n];
  restoreJob.current = n;
  restoreJob.attempts++;
  var st = $id('restorest-' + n);
  if (st) { st.className = 'setres-busy'; st.textContent = 'writing' + (restoreJob.attempts > 1 ? ' (attempt ' + restoreJob.attempts + ')' : '') + '...'; }
  if (status) { status.className = 'setres-busy'; status.textContent = 'Restoring setting ' + p.index + ' (' + (restoreJob.total - restoreJob.queue.length + 1) + ' of ' + restoreJob.total + ')...'; }
  websock_send(JSON.stringify({ ithosetupdate: p.index, value: p.backup }));
  if (restoreJob.timer) clearTimeout(restoreJob.timer);
  restoreJob.timer = setTimeout(function () {
    restoreJob.timer = null;
    restoreJobResult({ Index: p.index, result: 'timeout' }, 'no answer from the add-on', false);
  }, 15000);
}

function restoreJobResult(x, txt, ok) {
  if (!restoreJob.active || restoreJob.current === null) return;
  var n = restoreJob.current;
  var p = restoreJob.plan[n];
  if (x.Index !== p.index) return;
  if (restoreJob.timer) clearTimeout(restoreJob.timer);
  restoreJob.timer = null;
  var retryable = (x.result === 'timeout' || x.result === 'read_failed' || x.result === 'write_failed' || x.result === 'readback_failed');
  if (!ok && retryable && restoreJob.attempts < 3) {
    setTimeout(restoreNext, 500);
    return;
  }
  var st = $id('restorest-' + n);
  if (st) { st.className = ok ? 'setres-ok' : 'setres-err'; st.textContent = txt; }
  if (typeof x.Current === 'number') {
    var cur = $id('restorecur-' + n);
    if (cur) cur.textContent = x.Current;
    p.current = x.Current;
  }
  if (x.result === 'confirmed') restoreJob.counts.confirmed++;
  else if (x.result === 'unchanged') restoreJob.counts.unchanged++;
  else { restoreJob.counts.failed++; restoreJob.counts.failedIdx.push(p.index); }
  restoreJob.queue.shift();
  restoreJob.attempts = 0;
  restoreJob.current = null;
  setTimeout(restoreNext, 200);
}


document.addEventListener('DOMContentLoaded', function () {
  document.getElementById("layout").style.opacity = 0.3;
  document.getElementById("loader").style.display = "block";
  startWebsock();

  // Setup wizard mode
  if (typeof first_boot !== 'undefined' && first_boot) {
    initWizard(1);
  } else if (typeof wizard_step !== 'undefined' && wizard_step > 0) {
    initWizard(wizard_step);
  }

  // Helper: get value of checked radio by name
  function checkedVal(name) {
    var el = $q('input[name=\'' + name + '\']:checked');
    return el ? el.value : undefined;
  }

  // Wizard navigation buttons
  document.addEventListener('click', function (e) {
    var target = e.target;
    if (target.id === 'wizard-next') { e.preventDefault(); wizardNext(); return; }
    if (target.id === 'wizard-back') { e.preventDefault(); wizardBack(); return; }
    if (target.id === 'wizard-finish') { e.preventDefault(); wizardFinish(); return; }
    if (target.id === 'wizard-abort') { e.preventDefault(); wizardAbort(); return; }
    if (target.id === 'wiz-co2-optima') { e.preventDefault(); wizardSetCO2Choice(true); return; }
    if (target.id === 'wiz-co2-rft') { e.preventDefault(); wizardSetCO2Choice(false); return; }
    if (target.id === 'wiz-wifi-connect') {
      e.preventDefault();
      wizardSaveWifiSettings();
      wifiConnectStart();
      return;
    }
    if (target.id === 'wiz-mqtt-connect') {
      e.preventDefault();
      wizardSaveMqttSettings();
      getSettings('systemstat');
      if (wizardMqttInterval) clearInterval(wizardMqttInterval);
      wizardMqttInterval = setInterval(function () { getSettings('systemstat'); }, 2000);
      var statusEl = $id('wiz-mqtt-status');
      if (statusEl) { statusEl.textContent = 'Connecting...'; statusEl.className = ''; }
      return;
    }
  });

  //handle menu clicks
  document.addEventListener('click', function (event) {
    var link = event.target.closest('ul.pure-menu-list li a');
    if (link) {
      var page = link.getAttribute('href');
      update_page(page);
      $qa('li.pure-menu-item').forEach(function (el) { el.classList.remove('pure-menu-selected'); });
      link.parentElement.classList.add('pure-menu-selected');
      event.preventDefault();
      return;
    }
    if (event.target.id === 'headingindex' || event.target.closest('#headingindex')) {
      update_page('index');
      $qa('li.pure-menu-item').forEach(function (el) { el.classList.remove('pure-menu-selected'); });
      event.preventDefault();
      return;
    }
  });
  //wifi form: pick a network from the list, show or hide a password
  document.addEventListener('click', function (e) {
    var net = e.target.closest('.wifi-net');
    if (net) { wifiPickNetwork(net); return; }
    var eye = e.target.closest('.pw-eye');
    if (eye) {
      var inp = $id(eye.getAttribute('data-target'));
      if (inp) {
        inp.type = (inp.type === 'password') ? 'text' : 'password';
        eye.classList.toggle('on', inp.type === 'text');
      }
    }
  });
  document.addEventListener('change', function (e) {
    if (e.target.id === 'restorefile') {
      settingsBackupLoad(e.target.files && e.target.files[0]);
    }
  });
  //handle submit buttons
  document.addEventListener('click', function (e) {
    var btn = e.target.closest('button');
    if (!btn) return;
    var btnId = btn.id;
    if (!btnId) return;
    // the buttons sit inside forms: never let a click submit the form, also on early returns below
    e.preventDefault();

    if (btnId.startsWith('command-')) {
      const items = btnId.split('-');
      websock_send(`{"command":"${items[1]}"}`);
    }
    else if (btnId === 'wifisubmit') {
      hostname = $val('hostname');

      const wifi_passwd = $val('passwd');
      const wifi_appasswd = $val('appasswd');

      // Build secure_credentials for changed passwords
      const secure_credentials = {};
      const enc_passwd = secureCredentials.getEncryptedField(wifi_passwd);
      const enc_appasswd = secureCredentials.getEncryptedField(wifi_appasswd);
      if (enc_passwd) secure_credentials.passwd = enc_passwd;
      if (enc_appasswd) secure_credentials.appasswd = enc_appasswd;

      const wifiMsg = {
        wifisettings: {
          ssid: $val('ssid'),
          passwd: enc_passwd ? '********' : wifi_passwd,
          appasswd: enc_appasswd ? '********' : wifi_appasswd,
          dhcp: checkedVal('option-dhcp'),
          ip: $val('ip'),
          subnet: $val('subnet'),
          gateway: $val('gateway'),
          dns1: $val('dns1'),
          dns2: $val('dns2'),
          hostname: $val('hostname'),
          ntpserver: $val('ntpserver'),
          timezone: $val('timezone'),
          aptimeout: $val('aptimeout')
        }
      };
      if (Object.keys(secure_credentials).length > 0) {
        wifiMsg.wifisettings.secure_credentials = secure_credentials;
      }
      websock_send(JSON.stringify(wifiMsg));
      wifiConnectStart();
      // show the saved values again (passwords masked) once the add-on has stored them
      setTimeout(function () { if ($id('wififormslot') && !wizardActive) getSettings('wifisetup'); }, 3000);
    }
    //syssubmit
    else if (btnId === 'syssumbit') {
      if (!isValidJsonArray($val('api_settings_activated'))) {
        alert("error: Activated settings input value is not a valid JSON array!");
        return;
      }
      else {
        if (!areAllUnsignedIntegers(JSON.parse($val('api_settings_activated')))) {
          alert("error: Activated settings array contains non integer values!");
          return;
        }
      }

      const sys_passwd = $val('sys_password');
      const sys_secure_credentials = {};
      const enc_sys = secureCredentials.getEncryptedField(sys_passwd);
      if (enc_sys) sys_secure_credentials.sys_password = enc_sys;

      const sysMsg = {
        systemsettings: {
          sys_username: $val('sys_username'),
          sys_password: enc_sys ? '********' : sys_passwd,
          syssec_web: checkedVal('option-syssec_web'),
          syssec_api: checkedVal('option-syssec_api'),
          syssec_edit: checkedVal('option-syssec_edit'),
          api_normalize: checkedVal('option-api_normalize'),
          api_settings: checkedVal('option-api_settings'),
          api_reboot: checkedVal('option-api_reboot'),
          fw_check: checkedVal('option-fw_check'),
          api_settings_activated: JSON.parse($val('api_settings_activated')),
          syssht30: checkedVal('option-syssht30'),
          wifi_led_off: $val('wifi_led_off'),
          itho_rf_support: checkedVal('option-itho_rf_support'),
          itho_control_interface: checkedVal('option-itho_control_interface'),
          itho_rf_standalone: checkedVal('option-itho_rf_standalone'),
          itho_rf_status_poll: checkedVal('option-itho_rf_status_poll'),
          itho_rf_status_poll_idx: $val('itho_rf_status_poll_idx'),
          itho_rf_kwh: checkedVal('option-itho_rf_kwh'),
          itho_rf_filter_poll: $val('itho_rf_filter_poll'),
          itho_rf_filter_poll_idx: $val('itho_rf_filter_poll_idx'),
          itho_rf_co2_join: checkedVal('option-itho_rf_co2_join'),
          itho_rf_co2_status_req: checkedVal('option-itho_rf_co2_status_req'),
          itho_rf_co2_keepalive_demand: checkedVal('option-itho_rf_co2_keepalive_demand'),
          itho_rf_co2_keepalive_co2: checkedVal('option-itho_rf_co2_keepalive_co2'),
          itho_rf_co2_remote_idx: $val('itho_rf_co2_remote_idx'),
          itho_rf_co2_keepalive_freq: $val('itho_rf_co2_keepalive_freq'),
          itho_rf_co2_default_demand: $val('itho_rf_co2_default_demand'),
          itho_rf_co2_default_co2: $val('itho_rf_co2_default_co2'),
          itho_fallback: $val('itho_fallback'),
          itho_low: $val('itho_low'),
          itho_medium: $val('itho_medium'),
          itho_high: $val('itho_high'),
          itho_timer1: $val('itho_timer1'),
          itho_timer2: $val('itho_timer2'),
          itho_timer3: $val('itho_timer3'),
          itho_updatefreq: $val('itho_updatefreq'),
          itho_counter_updatefreq: $val('itho_counter_updatefreq'),
          itho_numvrem: $val('itho_numvrem'),
          //itho_numrfrem: $id('itho_numrfrem').value,
          itho_sendjoin: checkedVal('option-itho_sendjoin'),
          itho_sendjoin_idx: $val('itho_sendjoin_idx'),
          itho_forcemedium: checkedVal('option-itho_forcemedium'),
          itho_vremoteapi: checkedVal('option-itho_vremoteapi'),
          itho_pwm2i2c: checkedVal('option-itho_pwm2i2c'),
          itho_31da: checkedVal('option-itho_31da'),
          itho_31d9: checkedVal('option-itho_31d9'),
          itho_2401: checkedVal('option-itho_2401'),
          itho_4210: checkedVal('option-itho_4210'),
          itho_4f33: checkedVal('option-itho_4f33'),
          i2c_safe_guard: checkedVal('option-i2c_safe_guard'),
          i2c_sniffer: checkedVal('option-i2c_sniffer')
        }
      };
      if (Object.keys(sys_secure_credentials).length > 0) {
        sysMsg.systemsettings.secure_credentials = sys_secure_credentials;
      }
      websock_send(JSON.stringify(sysMsg));
      update_page('system');
    }
    else if (btnId === 'rfsumbit') {
      websock_send(JSON.stringify({
        systemsettings: {
          itho_rf_support: checkedVal('option-itho_rf_support'),
          itho_control_interface: checkedVal('option-itho_control_interface'),
          itho_rf_standalone: checkedVal('option-itho_rf_standalone'),
          itho_rf_status_poll: checkedVal('option-itho_rf_status_poll'),
          itho_rf_status_poll_idx: $val('itho_rf_status_poll_idx'),
          itho_rf_kwh: checkedVal('option-itho_rf_kwh'),
          itho_rf_filter_poll: $val('itho_rf_filter_poll'),
          itho_rf_filter_poll_idx: $val('itho_rf_filter_poll_idx'),
          itho_rf_co2_join: checkedVal('option-itho_rf_co2_join'),
          itho_rf_co2_status_req: checkedVal('option-itho_rf_co2_status_req'),
          itho_rf_co2_keepalive_demand: checkedVal('option-itho_rf_co2_keepalive_demand'),
          itho_rf_co2_keepalive_co2: checkedVal('option-itho_rf_co2_keepalive_co2'),
          itho_rf_co2_remote_idx: $val('itho_rf_co2_remote_idx'),
          itho_rf_co2_keepalive_freq: $val('itho_rf_co2_keepalive_freq'),
          itho_rf_co2_default_demand: $val('itho_rf_co2_default_demand'),
          itho_rf_co2_default_co2: $val('itho_rf_co2_default_co2')
        }
      }));
      update_page('rfsettings');
    }
    else if (btnId === 'syslogsubmit') {
      websock_send(JSON.stringify({
        logsettings: {
          loglevel: $val('loglevel'),
          syslog_active: checkedVal('option-syslog_active'),
          esplog_active: checkedVal('option-esplog_active'),
          webserial_active: checkedVal('option-webserial_active'),
          rfloglevel: $val('rfloglevel'),
          rfstats_log: checkedVal('option-rfstats_log'),
          logserver: $val('logserver'),
          logport: $val('logport'),
          logref: $val('logref')
        }
      }));
      update_page('syslog');
    }
    //mqttsubmit
    else if (btnId === 'mqttsubmit') {
      const mqtt_passwd = $val('mqtt_password');
      const mqtt_secure_credentials = {};
      const enc_mqtt = secureCredentials.getEncryptedField(mqtt_passwd);
      if (enc_mqtt) mqtt_secure_credentials.mqtt_password = enc_mqtt;

      const mqttMsg = {
        systemsettings: {
          mqtt_active: checkedVal('option-mqtt_active'),
          mqtt_serverName: $val('mqtt_serverName'),
          mqtt_username: $val('mqtt_username'),
          mqtt_password: enc_mqtt ? '********' : mqtt_passwd,
          mqtt_port: $val('mqtt_port'),
          mqtt_version: $val('mqtt_version'),
          mqtt_base_topic: $val('mqtt_base_topic'),
          mqtt_ha_topic: $val('mqtt_ha_topic'),
          mqtt_domoticzin_topic: $val('mqtt_domoticzin_topic'),
          mqtt_domoticzout_topic: $val('mqtt_domoticzout_topic'),
          mqtt_idx: $val('mqtt_idx'),
          sensor_idx: $val('sensor_idx'),
          mqtt_domoticz_active: checkedVal('option-mqtt_domoticz_active'),
          mqtt_ha_active: checkedVal('option-mqtt_ha_active')
        }
      };
      if (Object.keys(mqtt_secure_credentials).length > 0) {
        mqttMsg.systemsettings.secure_credentials = mqtt_secure_credentials;
      }
      websock_send(JSON.stringify(mqttMsg));
      update_page('mqtt');
    }
    else if (btnId === 'itho_llm') {
      // Auto-save remote config before entering learn/leave mode: the selected remote, or in the
      // wizard all remotes with visible dropdowns. On the RF devices page without a selection nothing
      // is saved (a join registers the remote itself), so the config is not saved once per row.
      var sel = checkedVal('optionsRemotes');
      var indices = [];
      if (sel != null) {
        indices.push(parseInt(sel));
      } else if ($id('wizard-indicators')) {
        for (var ri = 0; ri < 20; ri++) {
          if ($id('func_remote-' + ri)) indices.push(ri);
        }
      }
      for (var k = 0; k < indices.length; k++) {
        var idx = indices[k];
        var funcEl = $id('func_remote-' + idx);
        var remfunc = (!funcEl || typeof funcEl.value === 'undefined') ? 0 : funcEl.value;
        var typeEl = $id('type_remote-' + idx);
        var remtype = (!typeEl || typeof typeEl.value === 'undefined') ? 0 : typeEl.value;
        var nameEl = $id('name_remote-' + idx);
        var name = nameEl ? nameEl.value : 'remote' + idx;
        var id = $id('id_remote-' + idx) ? $id('id_remote-' + idx).value : '00,00,00';
        if (id == 'empty slot') id = "00,00,00";
        if (isHex(id.split(",")[0]) && isHex(id.split(",")[1]) && isHex(id.split(",")[2])) {
          websock_send(`{"itho_update_remote":${idx},"id":[${parseInt(id.split(",")[0], 16)},${parseInt(id.split(",")[1], 16)},${parseInt(id.split(",")[2], 16)}],"value":"${name}","remtype":${remtype},"remfunc":${remfunc}}`);
        }
      }
      setTimeout(function() { websock_send('{"itho_llm":true}'); }, 500);
    }
    else if (btnId === 'itho_remove_remote' || btnId === 'itho_remove_vremote') {
      var selected = checkedVal('optionsRemotes');
      if (selected == null) {
        alert("Please select a remote.")
      }
      else {
        var val = parseInt(selected, 10) + 1;
        remotesRefreshNeeded = true;
        websock_send('{"' + btnId + '":' + val + '}');
      }
    }
    else if (btnId === 'itho_update_remote' || btnId === 'itho_update_vremote') {
      var i = checkedVal('optionsRemotes');
      if (i == null) {
        alert("Please select a remote.");
      }
      else {
        var funcEl = $id('func_remote-' + i);
        var remfunc = (!funcEl || typeof funcEl.value === 'undefined') ? 0 : funcEl.value;
        var typeEl = $id('type_remote-' + i);
        var remtype = (!typeEl || typeof typeEl.value === 'undefined') ? 0 : typeEl.value;
        var id = $id('id_remote-' + i).value;
        if (id == 'empty slot') id = "00,00,00";
        if (isHex(id.split(",")[0]) && isHex(id.split(",")[1]) && isHex(id.split(",")[2])) {
          // A unit keeps the pairing it has for an id: a remote that was joined as another type is ignored
          var idEl = $id('id_remote-' + i);
          var sends = btnId === 'itho_update_vremote' || remfunc == 5;
          if (sends && typeEl && typeEl.name != remtype && id != '00,00,00' && idEl.dataset.savedId == idEl.value &&
            !confirm("The remote type changed but the ID is still the same.\n\nIf this remote was joined to the unit before, the unit remembers it as the old type and may ignore commands of the new type. Give the remote a new ID as well and join it again.\n\nSave with the same ID anyway?")) {
            return;
          }
          remotesRefreshNeeded = true;
          var txpEl = $id('txpower-' + i);
          var txp = txpEl ? parseInt(txpEl.value) : undefined;
          var msg = `{"${btnId}":${i},"id":[${parseInt(id.split(",")[0], 16)},${parseInt(id.split(",")[1], 16)},${parseInt(id.split(",")[2], 16)}],"value":"${$id('name_remote-' + i).value}","remtype":${remtype},"remfunc":${remfunc}`;
          if (txp !== undefined) msg += `,"tx_power":${txp}`;
          msg += '}';
          websock_send(msg);
        }
        else {
          alert("ID error, please use HEX notation separated by ',' (e.g. 'A1,34,7F')");
        }
      }
    }
    else if (btnId === 'update_rf_id') {
      var id = $id('module_rf_id_str').value;
      if (isHex(id.split(",")[0]) && isHex(id.split(",")[1]) && isHex(id.split(",")[2])) {
        websock_send(`{"update_rf_id":[${parseInt(id.split(",")[0], 16)},${parseInt(id.split(",")[1], 16)},${parseInt(id.split(",")[2], 16)}]}`);
      }
      else {
        alert("ID error, please use HEX notation separated by ',' (e.g. 'A1,34,7F')");
      }
    }
    else if (btnId === 'update_num_rf') {
      websock_send(JSON.stringify({
        systemsettings: {
          itho_numrfrem: $val('itho_numrfrem')
        }
      }));
    }
    else if (btnId === 'itho_copyid_vremote') {
      var i = checkedVal('optionsRemotes');
      if (i == null) {
        alert("Please select a remote.");
      }
      else {
        var val = parseInt(i, 10) + 1;
        websock_send(`{"copy_id":true, "index":${val}}`);
      }
    }
    else if (btnId.substr(0, 15) === 'ithosetrefresh-') {
      var row = parseInt(btnId.substr(15));
      var i = checkedVal('options-ithoset');
      if (i == null) {
        alert("Please select a row.");
      }
      else if (i != row) {
        alert("Please select the correct row.");
      }
      else {
        var checkedRadio = $q('input[name=\'options-ithoset\']:checked');
        if (checkedRadio) checkedRadio.checked = false;
        $qa('[id^=ithosetrefresh-]').forEach(function (el, index) {
          var ref = $id('ithosetrefresh-' + index);
          var upd = $id('ithosetupdate-' + index);
          if (ref) ref.classList.remove('pure-button-primary');
          if (upd) upd.classList.remove('pure-button-primary');
        });
        ['Current', 'Minimum', 'Maximum'].forEach(function (k) {
          var el = $id(k + '-' + i);
          if (el) el.innerHTML = "<div style='margin: auto;' class='dot-elastic'></div>";
        });
        websock_send('{"ithosetrefresh":' + i + '}');
      }
    }
    else if (btnId.substr(0, 14) === 'ithosetupdate-') {
      var row = parseInt(btnId.substr(14));
      var i = parseInt(checkedVal('options-ithoset'));
      if (i == null) {
        alert("Please select a row.");
      }
      else if (i != row) {
        alert("Please select the correct row.");
      }

      else if (restoreJob.active) {
        alert("A restore is running, wait until it has finished.");
      }
      else {
        var newval = parseFloat($id('name_ithoset-' + i).value);
        if (isNaN(newval)) {
          alert("Please enter a number.");
          return;
        }
        websock_send(JSON.stringify({ ithosetupdate: i, value: newval }));
        var res = $id('settings_update_result');
        if (res) { res.className = 'setres-busy'; res.textContent = 'Setting ' + i + ': writing and reading back...'; }

        var checkedRadio = $q('input[name=\'options-ithoset\']:checked');
        if (checkedRadio) checkedRadio.checked = false;
        $qa('[id^=ithosetrefresh-]').forEach(function (el, index) {
          var ref = $id('ithosetrefresh-' + index);
          var upd = $id('ithosetupdate-' + index);
          if (ref) ref.classList.remove('pure-button-primary');
          if (upd) upd.classList.remove('pure-button-primary');
        });
        ['Current', 'Minimum', 'Maximum'].forEach(function (k) {
          var el = $id(k + '-' + i);
          if (el) el.innerHTML = "<div style='margin: auto;' class='dot-elastic'></div>";
        });
      }
    }
    else if (btnId === 'resetwificonf') {
      if (confirm("This will reset the wifi config to factory default, are you sure?")) {
        websock_send('{"resetwificonf":true}');
      }
    }
    else if (btnId === 'resetsysconf') {
      if (confirm("This will reset the system configs files to factory default, are you sure?")) {
        websock_send('{"resetsysconf":true}');
      }
    }
    else if (btnId === 'resethadconf') {
      if (confirm("This will reset the HA Discovery configs to factory default, are you sure?")) {
        websock_send('{"resethadconf":true}');
        setTimeout(function () { var main = $id('main'); main.innerHTML = ''; main.insertAdjacentHTML('beforeend', html_hadiscovery); execScripts(main); }, 1000);
      }
    }
    else if (btnId === 'saveallconfigs') {
      websock_send('{"saveallconfigs":true}');
    }
    else if (btnId === 'reboot') {
      if (confirm("This will reboot the device, are you sure?")) {
        var rbs = $id('rebootscript');
        rbs.insertAdjacentHTML('beforeend', html_reboot_script);
        execScripts(rbs);
        websock_send('{"reboot":true}');
      }
    }
    else if (btnId === 'format') {
      if (confirm("This will erase all settings, are you sure?")) {
        websock_send('{"format":true}');
        $id('format').textContent = 'Formatting...';
      }
    }
    else if (btnId === 'wifiscan') {
      wifiScanStart();
    }
    else if (btnId === 'wifishowall') {
      var wl = $id('wifiscanresult');
      if (wl) wl.classList.add('all');
      btn.style.display = 'none';
    }
    else if (btnId.startsWith('button_vremote-')) {
      const items = btnId.split('-');
      websock_send(`{"vremote":${items[1]}, "command":"${items[2]}"}`);
    }
    else if (btnId.startsWith('button_remote-')) {
      const items = btnId.split('-');
      websock_send(`{"remote":${items[1]}, "command":"${items[2]}"}`);
    }
    else if (btnId.startsWith('button_sendco2-')) {
      const idx = btnId.split('-')[1];
      const val = $id('co2val-' + idx);
      if (val && val.value) {
        websock_send(`{"rfco2":${val.value}, "rfremoteindex":${idx}}`);
      }
    }
    else if (btnId.startsWith('button_senddemand-')) {
      const idx = btnId.split('-')[1];
      const val = $id('demandval-' + idx);
      if (val && val.value) {
        websock_send(`{"rfdemand":${val.value}, "rfremoteindex":${idx}}`);
      }
    }
    else if (btnId.startsWith('i2cdebug-')) {
      const cmd = btnId.split('-')[1];
      const ask = { identify: 'Send identify (03F0) to the unit?', deaeration: 'Start deaeration (4E34) on the heat pump? Only do this if you know what it does.' }[cmd];
      if (!ask || confirm(ask)) {
        $id(cmd === 'faulthistory' ? 'i2c_faulthistory' : 'i2c_result').textContent = 'Processing...';
        websock_send(JSON.stringify({ i2cdebug: cmd }));
      }
    }
    else if (btnId === 'i2craw_send') {
      const type = Number($id('i2craw_type').value);
      if (type === 4 || confirm('Send a write to the unit? This can change its behaviour.')) {
        $id('i2c_result').textContent = 'Processing...';
        websock_send(JSON.stringify({
          i2craw: {
            dest: parseInt($id('i2craw_dest').value, 16),
            class: parseInt($id('i2craw_class').value, 16),
            type: type,
            data: $id('i2craw_data').value
          }
        }));
      }
    }
    else if (btnId.startsWith('ithobutton-')) {
      const items = btnId.split('-');
      websock_send(`{"ithobutton":"${items[1]}"}`);
      if (items[1] == 'shtreset') $id('i2c_sht_reset').textContent = "Processing...";
    }
    else if (btnId.startsWith('button-')) {
      const items = btnId.split('-');
      websock_send(`{"button":"${items[1]}"}`);
    }
    else if (btnId.startsWith('rfdebug-')) {
      const items = btnId.split('-');
      // rflog_outer lives on the syslog page; null when clicked from
      // the debug page. Toggling sticks once syslog is visited later.
      const rflog = $id('rflog_outer');
      if (rflog && items[1] == 0) rflog.classList.add('hidden');
      if (rflog && items[1] > 0) rflog.classList.remove('hidden');
      if (items[1] == 12762) {
        websock_send(`{"rfdebug":${items[1]}, "faninfo":${$id('rfdebug-12762-faninfo').value}, "timer":${$id('rfdebug-12762-timer').value}}`);
      }
      else if (items[1] == 12761) {
        websock_send(`{"rfdebug":${items[1]}, "status":${$id('rfdebug-12761-status').value}, "fault":${$id('rfdebug-12761-fault').value}, "frost":${$id('rfdebug-12761-frost').value}, "filter":${$id('rfdebug-12761-filter').value}}`);

      }
      else {
        websock_send(`{"rfdebug":${items[1]}}`);
      }
    }
    else if (btnId === 'rfstatusreq-send-31DA' || btnId === 'rfstatusreq-send-31D9' || btnId === 'rfstatusreq-send-10D0') {
      const rflog = $id('rflog_outer');
      if (rflog) rflog.classList.remove('hidden');
      const opcode = btnId.slice(-4);
      const idx = parseInt($id('rfstatusreq-remote').value);
      const destRaw = ($id('rfstatusreq-destid').value || '').trim();
      let msg = `{"rfstatusrequest":true, "opcode":"${opcode}", "remote":${idx}`;
      if (destRaw) {
        // Accept "XX,XX,XX" or "XX:XX:XX" or "XX XX XX" hex triplet.
        const parts = destRaw.split(/[,: ]+/).filter(Boolean);
        if (parts.length === 3 && parts.every(p => /^[0-9a-fA-F]{1,2}$/.test(p))) {
          const bytes = parts.map(p => parseInt(p, 16));
          msg += `, "dest_id":[${bytes[0]},${bytes[1]},${bytes[2]}]`;
        } else {
          alert("dest ID must be a 3-byte hex triplet like 96,A4,3B");
          return;
        }
      }
      msg += `}`;
      websock_send(msg);
    }
    else if (btnId.startsWith('i2csniffer-')) {
      const items = btnId.split('-');
      if (items[1] == 0) $id('i2clog_outer').classList.add('hidden');
      if (items[1] > 0) $id('i2clog_outer').classList.remove('hidden');
      websock_send(`{"i2csniffer":${items[1]}}`);
    }
    else if (btnId === 'button2410') {
      websock_send(JSON.stringify({
        ithobutton: 2410,
        index: parseInt($id('itho_setting_id').value)
      }));
    }
    else if (btnId === 'button2410set') {
      websock_send(JSON.stringify({
        ithobutton: 24109,
        ithosetupdate: parseInt($id('itho_setting_id_set').value),
        value: parseFloat($id('itho_setting_value_set').value)
      }));
    }
    else if (btnId === 'buttonCE30') {
      $id('i2c_result').textContent = 'Processing...';
      websock_send(JSON.stringify({
        ithobutton: 0xCE30,
        ithotemp: parseFloat($id('itho_ce30_temp').value * 100.),
        ithotemptemp: parseFloat($id('itho_ce30_temptemp').value * 100.),
        ithotimestamp: $id('itho_ce30_timestamp').value
      }));
    }
    else if (btnId === 'buttonC000') { //CO2
      $id('i2c_result').textContent = 'Processing...';
      websock_send(JSON.stringify({
        ithobutton: 0xC000,
        itho_c000_speed1: Number($id('itho_c000_speed1').value),
        itho_c000_speed2: Number($id('itho_c000_speed2').value)
      }));
    }
    else if (btnId === 'button9298') { //CO2 value
      $id('i2c_result').textContent = 'Processing...';
      websock_send(JSON.stringify({
        ithobutton: 0x9298,
        itho_9298_val: Number($id('itho_9298_val').value)
      }));
    }
    else if (btnId === 'button4030') {
      if ($id('itho_4030_password').value == 'thisisunsafe') {
        websock_send(JSON.stringify({
          ithobutton: 4030,
          idx: Number($id('itho_4030_index').value),
          dt: Number($id('itho_4030_datatype').value),
          val: Number($id('itho_4030_value').value),
          chk: Number($id('itho_4030_checked').value),
        }));
      }
    }
    else if (btnId === 'ithogetsettings') {
      // the browser cache is shown on page load; this button always reads from the Itho
      if (settingsRetrieve.active || restoreJob.active) return;
      settingsRetrieveStart();
    }
    else if (btnId === 'ithoretryfailed') {
      if (settingsRetrieve.active || restoreJob.active) return;
      if (settingsRetrieve.phase === '' || settingsRetrieve.resends >= 5) {
        settingsRetrieveStart();
      }
      else {
        $id('ithoretryfailed').classList.add('hidden');
        settingsRetrieve.active = true;
        settingsRetrieve.retryRound = 0;
        settingsRetrieveFinish();
      }
    }
    else if (btnId === 'downloadsettings') {
      var backup = settingsRetrieve.fresh ? settingsBackupBuild() : null;
      if (!backup) {
        alert("The backup needs all settings freshly read from the Itho. Click 'Retrieve settings' first.");
        return;
      }
      let dataBlob = new Blob([JSON.stringify(backup, null, 1)], { type: 'application/json' });
      let downloadLink = document.createElement('a');
      downloadLink.href = window.URL.createObjectURL(dataBlob);
      var stamp = backup.created.replace(/[-:]/g, '').substring(0, 13).replace('T', '-');
      downloadLink.download = 'itho-settings-' + String(backup.itho_devtype).replace(/[^A-Za-z0-9]+/g, '_') + '-' + stamp + '.json';
      document.body.appendChild(downloadLink);
      downloadLink.click();
      document.body.removeChild(downloadLink);
    }
    else if (btnId === 'restoreselectall') { restoreSelect('all'); }
    else if (btnId === 'restoreselectdiff') { restoreSelect('diff'); }
    else if (btnId === 'restoreselectnone') { restoreSelect('none'); }
    else if (btnId === 'restoreselected') { restoreStart(); }
    else if (btnId === 'updatesubmit') {
      e.preventDefault();
      var form = $id('updateform');
      var data = new FormData(form);
      let filename = data.get('update')?.name;
      if (!filename || !filename.endsWith(".bin")) {
        count += 1;
        resetTimer();
        $id('message_box').style.display = 'block';
        $id('message_box').insertAdjacentHTML('beforeend', `<p class='messageP' id='mbox_p${count}'>Updater: file name error, please select a *.bin firmware file</p>`);
        removeAfter5secs(count);
        return;
      }
      $id('updatesubmit').classList.add('pure-button-disabled');
      $id('updatesubmit').textContent = 'Update in progress...';
      ['uploadProgress', 'updateProgress', 'uploadprg', 'updateprg'].forEach(function (id) { var el = $id(id); if (el) el.style.display = ''; });
      var xhr = new XMLHttpRequest();
      xhr.open('POST', '/update', true);
      xhr.upload.addEventListener('progress', function (evt) {
        if (evt.lengthComputable) {
          var per = Math.round(10 + (((evt.loaded / evt.total) * 100) * 0.9));
          $id('uploadprg').innerHTML = 'File upload progress: ' + per + '%';
          moveBar(per, "uploadBar");
        }
      }, false);
      xhr.onload = function () {
        moveBar(100, "updateBar");
        $id('updateprg').innerHTML = 'Firmware update progress: 100%';
        $id('updatesubmit').textContent = 'Update finished';
        $id('time').style.display = '';
        startCountdown();
      };
      xhr.onerror = function () {
        $id('updatesubmit').textContent = 'Update failed';
        $id('time').style.display = '';
        startCountdown();
      };
      xhr.send(data);
    }
    else if (btnId === 'hadreload') {
      ['ithostatusrdy', 'HADiscForm', 'save_update_had'].forEach(function (id) { $id(id).classList.add('hidden'); });
      $id('ithostatusrdy').innerHTML = '';
      setTimeout(function () { getSettings('hadiscinfo'); }, 1000);
    }
    else if (btnId === 'hadusenew') {
      $id('ithostatusrdy').classList.add('hidden');
      $id('ithostatusrdy').innerHTML = '';
    }
    else if (btnId === 'hadignore') {
      $id('ithostatusrdy').classList.add('hidden');
      $id('ithostatusrdy').innerHTML = '';
      let obj = localStorage.getItem("ithostatus");
      updateStatusTableFromCompactJson(JSON.parse(obj));
      localStorage.removeItem("ithostatus");
    }
    else if (btnId === 'spider_disc_start' || btnId === 'spider_disc_cancel' || btnId === 'spider_gw_bind') {
      websock_send(JSON.stringify({ spider_discovery: btnId === 'spider_disc_start' ? 'start' : btnId === 'spider_gw_bind' ? 'gateway' : 'cancel' }));
    }
    else if (btnId.startsWith('spider_set-')) {
      var spIdx = parseInt(btnId.split('-')[1], 10);
      var spVal = parseFloat($val('spider_sp-' + spIdx));
      if (isNaN(spVal)) alert('Please enter a setpoint.');
      else {
        websock_send(JSON.stringify({ spider_setpoint: { index: spIdx, setpoint: spVal } }));
        var spSt = $id('spider_set_status');
        if (spSt) spSt.textContent = spVal + ' \u00B0C sent. The Spider picks it up the next time it listens (usually within a few minutes, up to about 10 for a Spider with a relay); the table shows it until then.';
        setTimeout(function () { getSettings('ithoremotes'); }, 1000);
      }
    }
    else if (btnId === 'save_update_had') {
      var jsonvar = generateCompactJson();
      websock_send(JSON.stringify({
        hadiscsettings: jsonvar
      }));
    }
    e.preventDefault();
    return false;
  });
  //keep the message box on top on scroll
  window.addEventListener('scroll', function () {
    var el = $id('message_box');
    if (el && window.scrollY > 100 && el.style.position !== 'fixed') {
      el.style.position = 'fixed';
      el.style.top = '0px';
    }
  });
});

var timerHandle = setTimeout(function () {
  $id('message_box').style.display = 'none';
}, 5000);

function resetTimer() {
  window.clearTimeout(timerHandle);
  timerHandle = setTimeout(function () {
    $id('message_box').style.display = 'none';
  }, 5000);
}

function removeID(id) {
  var el = $id(id);
  if (el) el.remove();
}

function processElements(x) {
  for (var key in x) {
    if (x.hasOwnProperty(key)) {
      if (Array.isArray(x[key])) {
        x[key] = JSON.stringify(x[key]);
      }
      var el = $id(key);
      if (el && (el.matches('input') || el.matches('select'))) {
        if (el.value !== x[key]) {
          el.value = x[key];
        }
      }
      else if (el && el.matches('span')) {
        if (el.textContent !== x[key]) {
          el.textContent = x[key];
        }
      }
      else if (el && el.matches('a')) {
        el.href = x[key];
      }
      else {
        var radios = $qa(`input[name='option-${key}']`);
        if (radios[1]) {
          if (![...radios].some(r => r.checked)) {
            var target = document.querySelector(`input[name='option-${key}'][value='${x[key]}']`);
            if (target) target.checked = true;
          }
          radio(key, x[key]);
        }
      }
      $qa(`[name='${key}']`).forEach(function(nameEl) {
        if (nameEl.matches('span')) {
          if (nameEl.textContent !== x[key]) {
            nameEl.textContent = x[key];
          }
        }
      });
    }
  }
}

function removeAfter5secs(count) {
  new Promise(resolve => {
    setTimeout(() => {
      removeID('mbox_p' + count);
    }, 5000);
  });
}

function round(value, precision) {
  var multiplier = Math.pow(10, precision || 0);
  return Math.round(value * multiplier) / multiplier;
}

function getlog(url) {
  const xhr = new XMLHttpRequest();
  xhr.open("GET", url, true);
  xhr.onreadystatechange = function () {
    if (xhr.readyState == 4 && xhr.status == 200) {
      let res = xhr.responseText.split(/\r?\n/).reverse().slice(1).join("<br>");
      $id('dblog').innerHTML = res;
    }
  }
  xhr.onerror = (e) => {
    $id('dblog').innerHTML = xhr.statusText;
  };
  xhr.send(null);
}

function radio(origin, state) {
  if (origin == "dhcp") {
    var readOnly = (state == 'on');
    ['ip', 'subnet', 'gateway', 'dns1', 'dns2'].forEach(function (id) { var el = $id(id); if (el) el.readOnly = readOnly; });
    var portEl = $id('port');
    if (portEl) portEl.readOnly = false;
    var dhcpOn = $id('option-dhcp-on');
    var dhcpOff = $id('option-dhcp-off');
    if (dhcpOn) dhcpOn.disabled = false;
    if (dhcpOff) dhcpOff.disabled = false;
  }
  else if (origin == "mqtt_active") {
    var enabled = (state == 1);
    ['mqtt_serverName', 'mqtt_username', 'mqtt_password', 'mqtt_port', 'mqtt_base_topic', 'mqtt_ha_topic', 'mqtt_domoticzin_topic', 'mqtt_domoticzout_topic', 'mqtt_idx', 'sensor_idx'].forEach(function (id) { var el = $id(id); if (el) el.readOnly = !enabled; });
    ['option-mqtt_domoticz_active-0', 'option-mqtt_domoticz_active-1', 'option-mqtt_ha_active-1', 'option-mqtt_ha_active-0'].forEach(function (id) { var el = $id(id); if (el) el.disabled = !enabled; });
  }
  else if (origin == "mqtt_domoticz_active") {
    var display = (state == 1) ? '' : 'none';
    ['mqtt_domoticzin_topic', 'label-mqtt_domoticzin', 'label-mqtt_domoticzout', 'mqtt_domoticzout_topic', 'mqtt_idx', 'label-mqtt_idx', 'sensor_idx', 'label-sensor_idx'].forEach(function (id) { var el = $id(id); if (el) el.style.display = display; });
  }
  else if (origin == "mqtt_ha_active") {
    var display = (state == 1) ? '' : 'none';
    ['mqtt_ha_topic', 'label-mqtt_ha'].forEach(function (id) { var el = $id(id); if (el) el.style.display = display; });
  }
  else if (origin == "remote" || origin == "ithoset") {
    $qa(`[id^=name_${origin}-]`).forEach(function (el, index) {
      el.readOnly = (index != state);
    });
    $qa(`[id^=type_${origin}-]`).forEach(function (el, index) {
      el.disabled = (index != state);
    });
    $qa(`[id^=func_${origin}-]`).forEach(function (el, index) {
      el.disabled = (index != state);
    });
    $qa(`[id^=id_${origin}-]`).forEach(function (el, index) {
      el.readOnly = (index != state);
    });
    if (origin == "remote") {
      // The txpower dropdowns are only rendered for SEND remotes, so the
      // forEach iteration index is the position in the filtered list, not
      // the slot index. Parse the slot number from the element id instead.
      $qa('[id^=txpower-]').forEach(function (el) {
        var slot = parseInt(el.id.split('-')[1], 10);
        el.disabled = (slot != state);
      });
    }
    if (origin == "ithoset") {
      $qa('[id^=ithosetrefresh-]').forEach(function (el, index) {
        var ref = $id('ithosetrefresh-' + index);
        var upd = $id('ithosetupdate-' + index);
        if (ref) ref.classList.remove('pure-button-primary');
        if (upd) upd.classList.remove('pure-button-primary');
        if (index == state) {
          if (ref) ref.classList.add('pure-button-primary');
          if (upd) upd.classList.add('pure-button-primary');
        }
      });
    }
  }
}

function getSettings(pagevalue) {
  if (websock != null && websock.readyState === WebSocket.OPEN) {
    websock_send('{"' + pagevalue + '":true}');
  }
  else {
    if (debug) console.log("websock not open, rerequested: " + pagevalue);
    setTimeout(() => { getSettings(pagevalue); }, 250);
  }
}

// Fills the RF CO2 send-remote <select> on the system settings page with the
// non-empty SEND/RFTCO2 slots from cachedRemotes. Called on every fresh
// `remotes` payload (so a slot configured elsewhere shows up here without a
// manual reload) and after the systemsettings handler restores the saved
// `itho_rf_co2_remote_idx`. If no eligible remote exists, leaves a single
// disabled-looking option so the user understands why nothing's selectable.
// Live show/hide on the system settings page when the user flips the
// "Control interface" radio. The systemsettings handler does the same on
// page render — this just keeps the section in sync while the user is
// still on the page.
function toggleRfco2PeriodicSection(controlInterface) {
  var sec = $id('rfco2_periodic_section');
  if (!sec) return;
  if (controlInterface == 1) {
    sec.classList.remove('hidden');
    if (cachedRemotes) populateRfco2RemoteDropdown();
    else getSettings('ithoremotes');
  } else {
    sec.classList.add('hidden');
  }
}

function populateRfco2RemoteDropdown() {
  var sel = $id('itho_rf_co2_remote_idx');
  if (!sel) return;
  // Prefer the desired idx stashed by the systemsettings handler (the
  // persisted value, which the option list didn't exist for at the time).
  // Fall back to the current selection so a live edit isn't clobbered.
  var desired = sel.dataset.desiredIdx || sel.value;
  var eligible = (cachedRemotes || []).filter(function (r) {
    return r && r.remfuncname === 'send' && (r.remtypename === 'RFT CO2' || r.remtypename === 'Orcon CO2');
  });
  sel.innerHTML = '';
  if (eligible.length === 0) {
    var opt = document.createElement('option');
    opt.value = '0';
    opt.textContent = 'No RFT CO2 / Orcon CO2 send remote configured';
    sel.appendChild(opt);
    return;
  }
  eligible.forEach(function (r) {
    var opt = document.createElement('option');
    opt.value = r.index;
    opt.textContent = 'Slot ' + r.index + ' — ' + (r.name || 'unnamed');
    sel.appendChild(opt);
  });
  if (desired !== '' && sel.querySelector('option[value="' + desired + '"]')) {
    sel.value = desired;
  }
}

// Fills the RF status-poll send-remote <select> with the non-empty, bi-directional
// SEND slots from cachedRemotes (any type — RFT Spider, RFT CO2, RFT RV, ...), so
// the user can pick which remote drives the periodic 31DA/31D9 poll. Mirrors
// populateRfco2RemoteDropdown; the remote type is shown so bidirectional slots are
// easy to tell apart.
function populateStatusPollRemoteDropdown() {
  var sel = $id('itho_rf_status_poll_idx');
  if (!sel) return;
  var desired = sel.dataset.desiredIdx || sel.value;
  var eligible = (cachedRemotes || []).filter(function (r) {
    return r && r.remfuncname === 'send' && r.bidirectional;
  });
  sel.innerHTML = '';
  if (eligible.length === 0) {
    var opt = document.createElement('option');
    opt.value = '0';
    opt.textContent = 'No bi-directional send remote configured';
    sel.appendChild(opt);
    return;
  }
  eligible.forEach(function (r) {
    var opt = document.createElement('option');
    opt.value = r.index;
    opt.textContent = 'Slot ' + r.index + ' — ' + (r.name || 'unnamed') + ' (' + (r.remtypename || '') + ')';
    sel.appendChild(opt);
  });
  if (desired !== '' && sel.querySelector('option[value="' + desired + '"]')) {
    sel.value = desired;
  }
}

// Any send remote: the request is addressed to each monitored unit
function populateFilterPollRemoteDropdown() {
  var sel = $id('itho_rf_filter_poll_idx');
  if (!sel) return;
  var desired = sel.dataset.desiredIdx || sel.value;
  var eligible = (cachedRemotes || []).filter(function (r) {
    return r && r.remfuncname === 'send';
  });
  sel.innerHTML = '';
  if (eligible.length === 0) {
    var opt = document.createElement('option');
    opt.value = '0';
    opt.textContent = 'No send remote configured';
    sel.appendChild(opt);
    return;
  }
  eligible.forEach(function (r) {
    var opt = document.createElement('option');
    opt.value = r.index;
    opt.textContent = 'Slot ' + r.index + ': ' + (r.name || 'unnamed') + ' (' + (r.remtypename || '') + ')';
    sel.appendChild(opt);
  });
  if (desired !== '' && sel.querySelector('option[value="' + desired + '"]')) {
    sel.value = desired;
  }
}

//
// Reboot script
//
var secondsRemaining;
var intervalHandle;
function resetPage() {
  window.location.href = ('http://' + hostname + '.local');
}
function tick() {
  var timeDisplay = document.getElementById('time');
  if (timeDisplay == null)
    return;
  var sec = secondsRemaining - (Math.floor(secondsRemaining / 60) * 60);
  if (sec < 10) sec = '0' + sec;
  timeDisplay.innerText = `This page will reload to the start page in ${sec} seconds...`;
  if (secondsRemaining === 0) {
    clearInterval(intervalHandle);
    resetPage();
    return;
  }
  secondsRemaining--;
}
function startCountdown() {
  secondsRemaining = 30;
  intervalHandle = setInterval(tick, 1000);
}
function moveBar(nPer, element) {
  var elem = document.getElementById(element);
  if (elem !== null) elem.style.width = nPer + '%';
}
//
//
//

function updateSlider(value) {
  var val = parseInt(value);
  if (isNaN(val)) val = 0;
  sliderUserInput = Date.now();
  $id('ithotextval').innerHTML = val;
  websock_send(JSON.stringify({ 'itho': val }));
}

// Status pages refresh at the configured update frequency (the rate the firmware polls the Itho), at least 1 s, default 5 s
function statusRefreshMs() {
  var s = parseInt(localStorage.getItem('itho_updatefreq') || '5');
  if (isNaN(s) || s < 1) s = 5;
  return s * 1000;
}

// Heat pumps (WPU, air to water) get the dashboard instead of the fan controls on the landing page.
// Returns true when the dashboard is (now) shown. Called by the index page script and when the device type arrives.
var wpudashDemo = false; // '#wpudemo' shows the WPU demo data, '#wpudemoaw' the air to water demo
function showWpuDashIfHeatpump() {
  var devtype = localStorage.getItem('itho_devtype') || '';
  wpudashDemo = location.hash === '#wpudemoaw' ? 'aw' : location.hash === '#wpudemo' ? 'wpu' : false;
  if (devtype.indexOf('Heatpump') < 0 && !wpudashDemo) return false;
  if ($id('wpudash')) return true;
  if (!$id('sliderdiv')) return false; // not on the landing page
  var main = $id('main');
  main.innerHTML = '';
  main.insertAdjacentHTML('beforeend', html_wpudash);
  execScripts(main);
  return true;
}

//function to load html main content
var lastPageReq = "";
function update_page(page) {
  lastPageReq = page;
  sessionStorage.setItem('currentPage', page);
  clearTimeout(wifistat_to);
  clearTimeout(statustimer_to);
  clearTimeout(ithostatus_to);
  clearTimeout(hastatus_to);
  clearTimeout(rfstatus_to);
  clearTimeout(kwh_to);
  clearTimeout(co2c_to);
  clearTimeout(humc_to);
  if (remotesRefreshInterval) { clearInterval(remotesRefreshInterval); remotesRefreshInterval = null; }
  var main = $id('main');
  main.innerHTML = '';
  main.style.maxWidth = '768px';
  if (page == 'index') { main.insertAdjacentHTML('beforeend', html_index); }
  if (page == 'wifisetup') { main.insertAdjacentHTML('beforeend', html_wifisetup); }
  if (page == 'syslog') { main.insertAdjacentHTML('beforeend', html_syslog); }
  if (page == 'system') {
    main.insertAdjacentHTML('beforeend', html_systemsettings_start);
    var sf = $id('sys_fieldset');
    sf.insertAdjacentHTML('beforeend', html_systemsettings_end);
  }
  if (page == 'rfsettings') {
    main.insertAdjacentHTML('beforeend', '<div class="header"><h1>RF settings</h1></div><p>Configuration of the CC1101 RF module and RF control.</p><form class="pure-form pure-form-aligned"><fieldset id="rf_fieldset"></fieldset></form>');
    var rff = $id('rf_fieldset');
    rff.insertAdjacentHTML('beforeend', html_systemsettings_cc1101);
    rff.insertAdjacentHTML('beforeend', '<div class="pure-controls"><button id="rfsumbit" class="pure-button pure-button-primary">Save</button></div>');
    getSettings('syssetup');
  }
  if (page == 'itho') { main.insertAdjacentHTML('beforeend', html_ithosettings); }
  if (page == 'status') { main.insertAdjacentHTML('beforeend', html_ithostatus); }
  if (page == 'remotes') { main.insertAdjacentHTML('beforeend', html_remotessetup); }
  if (page == 'rfstatus') { main.insertAdjacentHTML('beforeend', html_rfstatus); }
  if (page == 'wpu') { main.insertAdjacentHTML('beforeend', html_wpu); main.style.maxWidth = '1200px'; }
  if (page == 'kwhmeters') { main.insertAdjacentHTML('beforeend', html_kwhmeters); }
  if (page == 'co2control') { main.insertAdjacentHTML('beforeend', html_co2control); }
  if (page == 'humcontrol') { main.insertAdjacentHTML('beforeend', html_humcontrol); }
  if (page == 'vremotes') { main.insertAdjacentHTML('beforeend', html_vremotessetup); }
  if (page == 'mqtt') { main.insertAdjacentHTML('beforeend', html_mqttsetup); }
  if (page == 'api') { main.insertAdjacentHTML('beforeend', html_api); }
  if (page == 'swagger') { main.insertAdjacentHTML('beforeend', html_swagger); main.style.maxWidth = '1600px'; }
  if (page == 'help') { main.insertAdjacentHTML('beforeend', html_help); }
  if (page == 'reset') { main.insertAdjacentHTML('beforeend', html_reset); }
  if (page == 'update') { main.insertAdjacentHTML('beforeend', html_update); }
  if (page == 'debug') { main.insertAdjacentHTML('beforeend', html_debug); main.style.maxWidth = '1600px'; }
  if (page == 'i2cdebug') { main.insertAdjacentHTML('beforeend', html_i2cdebug); }
  if (page == 'hadiscovery') { main.insertAdjacentHTML('beforeend', html_hadiscovery); }
  if (page == 'wizard') { main.insertAdjacentHTML('beforeend', html_wizard); }
  execScripts(main);
}

//handle menu collapse on smaller screens
window.onload = function () {
  (function (window, document) {
    var layout = document.getElementById('layout'),
      menu = document.getElementById('menu'),
      menuLink = document.getElementById('menuLink'),
      content = document.getElementById('main');
    function toggleClass(element, className) {
      var classes = element.className.split(/\s+/),
        length = classes.length,
        i = 0;
      for (; i < length; i++) {
        if (classes[i] === className) {
          classes.splice(i, 1);
          break;
        }
      }
      if (length === classes.length) {
        classes.push(className);
      }
      element.className = classes.join(' ');
    }
    function toggleAll(e) {
      var active = 'active';
      e.preventDefault();
      toggleClass(layout, active);
      toggleClass(menu, active);
      toggleClass(menuLink, active);
    }
    menuLink.onclick = function (e) {
      toggleAll(e);
    };
    content.onclick = function (e) {
      if (menu.className.indexOf('active') !== -1) {
        toggleAll(e);
      }
    };
  }(this, this.document));
};

function ValidateIPaddress(ipaddress) {
  if (/^(25[0-5]|2[0-4][0-9]|[01]?[0-9][0-9]?)\.(25[0-5]|2[0-4][0-9]|[01]?[0-9][0-9]?)\.(25[0-5]|2[0-4][0-9]|[01]?[0-9][0-9]?)\.(25[0-5]|2[0-4][0-9]|[01]?[0-9][0-9]?)$/.test(ipaddress)) {
    return true;
  }
  return false;
}

function isHex(hex) {
  if (typeof hex === 'string') {
    if (hex.length === 1)
      hex = "0" + hex;

    return hex.length === 2
      && !isNaN(Number('0x' + hex))
  }
  return false;
}

function isUnsignedInteger(value) {
  return Number.isInteger(value) && value >= 0;
}

function areAllUnsignedIntegers(array) {
  return array.every(isUnsignedInteger);
}

function isValidJsonArray(input) {
  try {
    const parsed = JSON.parse(input);
    return Array.isArray(parsed);
  } catch (e) {
    return false;
  }
}

function returnMqttState(state) {
  state = state + 5;
  var states = ["Disabled", "Connection Timeout", "Connection Lost", "Connection Failed", "Disconnected", "Connected", "MQTT version unsupported", "Client ID rejected", "Server Unavailable", "Bad Credentials", "Client Unauthorized"];
  var button = "";
  if (state == 0) {
    button = "";
  }
  else if (state < 5) {
    button = "button-error";
  }
  else if (state > 5) {
    button = "button-warning";
  }
  else {
    button = "button-success";
  }
  return { "state": states[state], "button": button };
}

// ---- wifi form, shared by the wifi page and step 1 of the setup wizard (html_wifiform.html) ----
var WIFI_LIST_SHORT = 6;      // networks shown before "Show all"
var wifiScanNames = [];       // names in the list, one line per name (strongest access point first)
var wifiScanTimer = null;
var wifiSavedSsid = '';
var wifiConnectWatch = null;  // set while waiting for the result of a save

function wifiFormInit(mode) {
  var slot = $id('wififormslot');
  if (!slot) return;
  slot.innerHTML = html_wifiform;
  if (mode === 'wizard') {
    var b = $id('wifisubmit');
    b.id = 'wiz-wifi-connect';
    b.textContent = 'Connect';
    slot.querySelectorAll('.wifi-page-only').forEach(function (el) { el.style.display = 'none'; });
  }
  wifiConnectWatch = null;
  getSettings('wifisetup');
  wifiScanStart();
}

function wifiScanStart() {
  var list = $id('wifiscanresult');
  if (!list) return;
  list.innerHTML = '';
  list.classList.remove('all');
  wifiScanNames = [];
  var all = $id('wifishowall');
  if (all) all.style.display = 'none';
  wifiScanStatus('Scanning...');
  clearTimeout(wifiScanTimer);
  wifiScanTimer = setTimeout(function () { wifiScanDone(-1); }, 25000);
  getSettings('wifiscan');
}

function wifiScanStatus(txt) {
  var st = $id('wifiscanstatus');
  if (!st) return;
  st.textContent = txt;
  st.style.display = txt ? '' : 'none';
}

function wifiScanAdd(x) {
  var list = $id('wifiscanresult');
  if (!list || !x || !x.ssid || wifiScanNames.indexOf(x.ssid) !== -1) return;
  wifiScanNames.push(x.ssid);
  var row = document.createElement('button');
  row.type = 'button';
  row.className = 'wifi-net' + (wifiScanNames.length > WIFI_LIST_SHORT ? ' more' : '');
  row.setAttribute('data-ssid', x.ssid);
  row.setAttribute('data-sec', x.sec);
  row.innerHTML = returnSignalSVG(x.sigval) + returnWifiSecSVG(x.sec) + '<span class="wifi-nm"></span>';
  row.querySelector('.wifi-nm').textContent = x.ssid;
  list.appendChild(row);
  wifiMarkSelected();
}

function wifiScanDone(count) {
  clearTimeout(wifiScanTimer);
  if (!$id('wifiscanresult')) return;
  var n = wifiScanNames.length;
  if (n === 0) wifiScanStatus(count < 0 ? 'The scan gave no result, try again.' : 'No networks found.');
  else wifiScanStatus('');
  var all = $id('wifishowall');
  if (all && n > WIFI_LIST_SHORT && !$id('wifiscanresult').classList.contains('all')) {
    all.textContent = 'Show all ' + n + ' networks';
    all.style.display = '';
  }
}

function wifiMarkSelected() {
  var ssidEl = $id('ssid');
  if (!ssidEl) return;
  $qa('.wifi-net').forEach(function (el) {
    el.classList.toggle('sel', el.getAttribute('data-ssid') === ssidEl.value);
  });
}

function wifiPickNetwork(row) {
  var ssidEl = $id('ssid');
  var pw = $id('passwd');
  if (!ssidEl) return;
  var ssid = row.getAttribute('data-ssid');
  // another network than the saved one: the masked password does not belong to it
  if (pw && ssid !== wifiSavedSsid) pw.value = '';
  ssidEl.value = ssid;
  wifiMarkSelected();
  if (pw && row.getAttribute('data-sec') != '1') pw.focus();
}

function wifiResult(cls, txt) {
  var el = $id('wifi-result');
  if (!el) return;
  el.className = 'wifi-result ' + cls;
  el.textContent = txt;
}

function wifiConnectStart() {
  wifiConnectWatch = { t: Date.now(), down: false };
  wifiResult('info', 'Saved. Connecting...');
}

// Called with every wifi status message; reports the outcome of the last save once.
function wifiConnectCheck(stat) {
  var w = wifiConnectWatch;
  if (!w) return;
  if (!$id('wifi-result')) { wifiConnectWatch = null; return; }
  var elapsed = Date.now() - w.t;
  if (stat.wificonnstat === 'Connected') {
    // the add-on needs a moment to store the settings and drop the old connection
    if (w.down || elapsed > 6000) {
      wifiConnectWatch = null;
      wifiResult('ok', 'Connected to ' + stat.wifissid + ', IP address ' + stat.wifiip);
    }
    return;
  }
  w.down = true;
  if (elapsed < 4000) return;
  var fail = '';
  if (stat.wifireason === 'wrong_password') fail = 'Could not log in to the network. Check the password.';
  else if (stat.wifireason === 'not_found' || stat.wificonnstat === 'Network not found') fail = 'Network not found. Check the name; only 2.4 GHz networks can be used.';
  else if (elapsed > 40000) fail = 'Could not connect. Check the network name and the password.';
  if (fail) {
    wifiConnectWatch = null;
    wifiResult('fail', fail);
  }
}

//functions to generate SVG images
function returnSignalSVG(signalVal) {
  var c = function (threshold) { return signalVal > threshold ? '000000' : 'cccccc'; };
  return `<svg id='svgSignalImage' width=28 height=28 xmlns='http://www.w3.org/2000/svg' viewBox='0 0 96 120' style='enable-background:new 0 0 96 96;' xml:space='preserve'><rect x='5' y='70.106' width='13.404' height='13.404' rx='2' ry='2' fill='#${c(0)}'/><rect x='24.149' y='56.702' width='13.404' height='26.809' rx='2' ry='2' fill='#${c(1)}'/><rect x='43.298' y='43.298' width='13.404' height='40.213' rx='2' ry='2' fill='#${c(2)}'/><rect x='62.447' y='29.894' width='13.403' height='53.617' rx='2' ry='2' fill='#${c(3)}'/><rect x='81.596' y='16.489' width='13.404' height='67.021' rx='2' ry='2' fill='#${c(4)}'/></svg>`;
}

function returnWifiSecSVG(secVal) {
  var inner = '';
  if (secVal == 2) {
    inner = '<g><path d=\'M64,41h-4v-8.2c0-6.6-5.4-12-12-12s-12,5.4-12,12V41h-4c-2.2,0-4,2-4,4.2v22c0,4.4,3.6,7.8,8,7.8h24c4.4,0,8-3.3,8-7.8v-22   C68,43,66.2,41,64,41z M40,32.8c0-4.4,3.6-8,8-8s8,3.6,8,8V41H40V32.8z M64,67.2c0,2.2-1.8,3.8-4,3.8H36c-2.2,0-4-1.5-4-3.8V45h32   V67.2z\'/><g><path d=\'M48,62c-1.1,0-2-0.9-2-2v-2c0-1.1,0.9-2,2-2s2,0.9,2,2v2C50,61.1,49.1,62,48,62z\'/></g></g>';
  } else if (secVal == 1) {
    inner = '<g><path d=\'M66,20.8c-6.6,0-12,5.4-12,12V41H32c-2.2,0-4,2-4,4.2v22c0,4.4,3.6,7.8,8,7.8h24c4.4,0,8-3.3,8-7.8v-22   c0-2.2-1.8-4.2-4-4.2h-6v-8.2c0-4.4,3.6-8,8-8s8,3.6,8,8V36h4v-3.2C78,26.1,72.6,20.8,66,20.8z M64,67.2c0,2.2-1.8,3.8-4,3.8H36   c-2.2,0-4-1.5-4-3.8V45h32V67.2z\'/><g><path d=\'M48,62c-1.1,0-2-0.9-2-2v-2c0-1.1,0.9-2,2-2s2,0.9,2,2v2C50,61.1,49.1,62,48,62z\'/></g></g>';
  } else {
    inner = '<path d=\'M52.7,18.9c-9-0.9-19.1,4.5-21.4,18.3l6.9,1.2c1.7-10,8.4-13.1,14-12.6c4.8,0.4,9.8,3.6,9.8,9c0,4.4-2.5,6.8-6.6,10.1  c-3.9,3.2-8.7,7.3-8.7,14.6v6.1h6.9v-6.1c0-3.9,2.3-6,6.2-9.2c4-3.4,9.1-7.7,9.1-15.5C68.8,26.3,62.1,19.7,52.7,18.9z\'/><rect x=\'46.6\' y=\'73.4\' width=\'6.9\' height=\'7.8\'/>';
  }
  return `<svg id='svgSignalImage' width=30 height=30 xmlns='http://www.w3.org/2000/svg' viewBox='0 0 96 120' style='enable-background:new 0 0 96 96;' xml:space='preserve'>${inner}</svg>`;
}

var remotesCount;
var remtypes = [
  ["RFT CVE", 0x22F1, ['away', 'low', 'medium', 'high', 'timer1', 'timer2', 'timer3', 'join', 'leave']],
  ["RFT AUTO", 0x22F3, ['away', 'auto', 'autonight', 'low', 'high', 'timer1', 'timer2', 'timer3', 'join', 'leave']],
  ["RFT-N", 0x22F5, ['away', 'low', 'medium', 'high', 'timer1', 'timer2', 'timer3', 'join', 'leave']],
  ["RFT AUTO-N", 0x22F4, ['auto', 'autonight', 'low', 'high', 'timer1', 'timer2', 'timer3', 'join', 'leave']],
  ["RFT DF/QF", 0x22F8, ['low', 'high', 'cook30', 'cook60', 'timer1', 'timer2', 'timer3', 'join', 'leave']],
  ["RFT RV", 0x12A0, ['auto', 'autonight', 'low', 'medium', 'high', 'timer1', 'timer2', 'timer3', 'join', 'leave']],
  ["RFT CO2", 0x1298, ['auto', 'autonight', 'low', 'medium', 'high', 'timer1', 'timer2', 'timer3', 'join', 'leave']],
  ["RFT PIR", 0x2E10, ['motion_on', 'motion_off', 'join', 'leave']],
  ["RFT Spider", 0x22F2, ['auto', 'autonight', 'low', 'medium', 'high', 'timer1', 'timer2', 'timer3', 'join', 'leave']],
  ["Orcon 15RF", 0x6710, ['away', 'low', 'medium', 'high', 'auto', 'timer1', 'timer2', 'timer3', 'join', 'leave']],
  ["Orcon CO2", 0x6711, ['away', 'low', 'medium', 'high', 'auto', 'timer1', 'timer2', 'timer3', 'join', 'leave']],
  ["RF (old protocol)", 0x6720, ['low', 'medium', 'high', 'timer1', 'timer2', 'timer3', 'join', 'leave']],
  ["RF (old protocol, variant 2)", 0x6721, ['low', 'medium', 'high', 'timer1', 'timer2', 'timer3', 'join', 'leave']]
];
// Bi-directional remotes need a join handshake that only exists over RF, not for virtual remotes (#405)
var remtypesBidirectional = [0x22F5, 0x22F4, 0x12A0, 0x1298, 0x22F2, 0x6710, 0x6711];
// RF-only types, not offered for virtual remotes: the bi-directional ones and the old (pre-RAMSES) protocol
var remtypesRfOnly = remtypesBidirectional.concat([0x6720, 0x6721]);

var remfuncs = [
  ["Receive", 1],
  ["Monitor Only", 3],
  ["Send", 5]
];

function addRemoteButtons(container, remfunc, remtype, vremotenum, seperator) {
  var remfuncname = (remfunc == 1 || remfunc == 5) ? "remote" : "vremote";
  for (const item of remtypes) {
    if (remtype == item[1]) {
      var newinner = '';
      for (var i = 0; i < item[2].length; ++i) {
        if (seperator) {
          if (i == 0 || item[2][i] == 'cook30' || item[2][i] == 'timer1' || (item[2].length == 10 && item[2][i] == 'low') || item[2][i] == 'join') { newinner += `<div style="text-align: center;margin: 2em 0 0 0;">`; }
        }

        newinner += `<button value='${item[2][i]}_remote-${vremotenum}' id='button_${remfuncname}-${vremotenum}-${item[2][i]}' class='pure-button pure-button-primary'>${item[2][i].charAt(0).toUpperCase() + item[2][i].slice(1)}</button>\u00A0`;

        if (seperator) {
          if (item[2][i] == 'high' || item[2][i] == 'cook60' || item[2][i] == 'timer3' || (item[2].length == 10 && item[2][i] == 'autonight') || item[2][i] == 'leave') {
            newinner += '</div>';
            container.insertAdjacentHTML('beforeend', newinner);
            newinner = '';
          }
        }
        else {
          container.insertAdjacentHTML('beforeend', newinner);
          newinner = '';
        }

      }
    }
  }
}

// Landing page: mark the active mode on the virtual remote buttons (timers excluded, the
// unit always reports timer 3), show the timer remaining and warn when PWM2I2C has no
// effect (fan not in medium or auto)
function updateFanMode(fanInfo, timerSec) {
  var el = $id('fanmode');
  if (!el) return;
  var mode = (typeof fanInfo === 'string') ? fanInfo : '';
  var timer = mode.indexOf('timer') === 0;
  var secs = parseInt(timerSec) || 0;
  var cmd = timer ? '' : mode;
  $qa('#reminterface button[id^="button_vremote-"]').forEach(function (b) {
    var p = b.id.split('-');
    b.classList.toggle('button-success', cmd !== '' && p[p.length - 1] === cmd);
  });
  var html = '';
  if (timer || secs > 0) {
    var left = secs >= 60 ? Math.round(secs / 60) + ' min' : secs + ' s';
    html = 'Timer active' + (secs > 0 ? ', ' + left + ' remaining' : '');
  }
  // with force medium on the add-on sends medium or auto itself before every command
  var rfco2 = typeof itho_control_interface !== 'undefined' && itho_control_interface === 1;
  var pwm = itho_pwm2i2c == 1 && !hw_revision.startsWith('NON-CVE ') && !rfco2;
  var forced = typeof itho_forcemedium !== 'undefined' && itho_forcemedium == 1;
  if (pwm && !forced && mode !== '' && mode !== 'medium' && mode !== 'auto') {
    html += (html ? '<br>' : '') + '<span style="color:#df7514;">The slider and buttons only work when the fan is in medium or auto mode. Join a virtual remote to the fan and switch on "Force medium/auto mode" in the system settings.</span>';
  }
  el.innerHTML = html;
}


// ---- Autotemp system overview (landing page): room configuration from the add-on, live values from the status ----
var atData = null;
var atStatusData = null;
var atColors = ['#9ecae1', '#fdae6b', '#a1d99b', '#fc9fb5', '#bcbddc', '#fdd0a2',
  '#c7e9c0', '#f2b6d2', '#c6dbef', '#e6c889', '#b3e2cd', '#d9b8a6'];

function atColor(letter) { return atColors[letter.charCodeAt(0) - 65] || '#ddd'; }

function atAge(s) {
  if (s < 60) return s + ' s ago';
  if (s < 3600) return Math.round(s / 60) + ' min ago';
  return Math.round(s / 3600) + ' h ago';
}

// Status keys are labels ("Room 1 temp") or normalized names ("room-1-temp"), depending on a
// system setting; compare them with everything but letters and digits removed.
function atNorm(k) { return String(k).toLowerCase().replace(/[^a-z0-9]/g, ''); }
function atVal(names) {
  if (!atStatusData) return undefined;
  for (var i = 0; i < names.length; i++) {
    var v = atStatusData[atNorm(names[i])];
    if (v !== undefined) return v;
  }
  return undefined;
}

function atShowStatus(x) {
  atStatusData = {};
  Object.keys(x).forEach(function (k) { atStatusData[atNorm(k)] = x[k]; });
  atRender();
}

function atStatusText(x) {
  switch (x.state) {
    case 'reading': return 'Reading...';
    case 'none': return 'Not read yet.';
    case 'unsupported': return 'The Autotemp does not answer room-configuration requests.';
    case 'error': return 'Reading failed, try again.';
  }
  var t = x.rooms.length + ' rooms, product version ' + x.product_version + ', list version ' + x.list_version;
  if ('age' in x) t += ', read ' + atAge(x.age);
  if (x.state === 'partial') t += ' (fitted valves not answered: every valve in a room is shown as fitted)';
  return t + '.';
}

function atShowRooms(x) {
  if (!$id('atStatus')) return; // page no longer open
  if (x.state === 'not_autotemp') {
    var n = $id('atNotAt');
    n.textContent = 'Only available when an Itho Autotemp is connected' + (x.device ? ' (connected: ' + x.device + ').' : '.');
    n.classList.remove('hidden');
    $id('atContent').classList.add('hidden');
    return;
  }
  $id('atStatus').textContent = atStatusText(x);
  $id('atRefresh').disabled = x.state === 'reading';
  var w = (x.warnings || []).slice();
  if (x.stale) w.push('The connected device changed since this read; read again.');
  var wl = $id('atWarn');
  wl.innerHTML = '';
  w.forEach(function (t) { var li = document.createElement('li'); li.textContent = t; wl.appendChild(li); });
  wl.classList.toggle('hidden', w.length === 0);
  if (x.state === 'reading') return; // keep the current view until the read is done
  atData = x;
  if ($id('atDownload')) $id('atDownload').disabled = !x.rooms;
  atNamesForm(x.rooms || []);
  atRender();
}

// The room names form: one input per room the Autotemp has; typing is kept across status refreshes
function atNamesForm(rooms) {
  var box = $id('atNames');
  if (!box) return;
  var current = {};
  box.querySelectorAll('input').forEach(function (inp) { current[inp.getAttribute('data-letter')] = inp.value; });
  var h = '';
  rooms.forEach(function (r) {
    var v = (r.letter in current) ? current[r.letter] : (r.name || '');
    h += '<label style="display:flex;align-items:center;gap:.4em;"><span style="display:inline-block;width:1.4em;height:1.4em;line-height:1.4em;text-align:center;border-radius:4px;background:' + atColor(r.letter) + ';font-weight:bold;">' + r.letter + '</span>' +
      '<input type="text" maxlength="23" data-letter="' + r.letter + '" value="' + atEsc(v) + '" style="flex:1;" placeholder="Room ' + r.letter + '"></label>';
  });
  box.innerHTML = h;
  $id('atNamesBox').classList.toggle('hidden', rooms.length === 0);
}

function atRoomTitle(r) { return r.name ? r.name : 'Room ' + r.letter; }

function atFmt(v, unit) {
  if (v === undefined || v === null) return '–';
  return (typeof v === 'number' ? Math.round(v * 100) / 100 : v) + (unit || '');
}

// System overview drawing: heat source, flow and return, one manifold per distributor with its
// twelve ports, the rooms with their thermostat values. Generated from atData, live values from
// the status. SVG text only: no template literals or backslashes in this file (embedded as JS string).
function atEsc(t) { return String(t).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/"/g, '&quot;'); }
function atDrawSvg() {
  var box = $id('atDraw');
  if (!box || !atData || !atData.rooms) return;
  var dists = atData.distributors || [];
  var rooms = atData.rooms || [];
  // manifolds on top, below them the heat source with the room cards next to it
  var portW = 52, portGap = 6, portX0 = 110, manH = 118, manY0 = 10;
  // ports after the last valve in use (fitted or linked to a room) on any distributor are left out
  var nPorts = 1;
  dists.forEach(function (d) { (d.valves || []).forEach(function (v, vi) { if (v.fitted || (v.rooms || []).length) nPorts = Math.max(nPorts, vi + 1); }); });
  var hsX = 20, hsW = 150, hsGap = 16;
  var roomW = 150, roomH = 82, roomGap = 10;
  var roomsX = hsX + hsW + hsGap;
  var W = Math.max(roomsX + 3 * (roomW + roomGap) + 10, portX0 + nPorts * (portW + portGap) + 30);
  var perRow = Math.max(1, Math.floor((W - roomsX - 10) / (roomW + roomGap)));
  var roomRows = rooms.length ? Math.ceil(rooms.length / perRow) : 0;
  var manBottom = manY0 + dists.length * manH;
  var lowerY = manBottom + 24;
  var lowerH = Math.max(roomH, roomRows * (roomH + roomGap) - roomGap);
  var H = lowerY + lowerH + 10;
  var o = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 ' + W + ' ' + H + '" style="width:100%;max-width:' + W + 'px;height:auto;display:block;font-family:sans-serif;">';
  var flowX = hsX + 30, retX = hsX + 62;
  // heat source block, risers go up from its top edge to the manifolds
  var hs = atVal(['Heat source']), pw = atVal(['Desired power %', 'Desired power perc']), mode = atVal(['Mode']);
  var hsH = Math.max(roomH, lowerH);
  o += '<rect x="' + hsX + '" y="' + lowerY + '" width="' + hsW + '" height="' + hsH + '" rx="8" fill="#f4f4f4" stroke="#888"/>';
  o += '<text x="' + (hsX + hsW / 2) + '" y="' + (lowerY + 22) + '" text-anchor="middle" font-size="14" font-weight="bold">Heat source</text>';
  var hsLines = [];
  if (hs !== undefined) hsLines.push('type ' + hs);
  if (pw !== undefined) hsLines.push('power ' + pw + ' %');
  if (mode !== undefined) hsLines.push('mode ' + mode);
  hsLines.forEach(function (t, i) {
    o += '<text x="' + (hsX + hsW / 2) + '" y="' + (lowerY + 42 + i * 17) + '" text-anchor="middle" font-size="12" fill="#555">' + atEsc(t) + '</text>';
  });
  var firstY = manY0 + 40;
  o += '<line x1="' + flowX + '" y1="' + lowerY + '" x2="' + flowX + '" y2="' + firstY + '" stroke="#d9534f" stroke-width="6"/>';
  o += '<line x1="' + retX + '" y1="' + lowerY + '" x2="' + retX + '" y2="' + (firstY + 22) + '" stroke="#5b9bd5" stroke-width="6"/>';
  o += '<text x="' + (flowX - 8) + '" y="' + (lowerY - 6) + '" text-anchor="end" font-size="10" fill="#d9534f">flow</text>';
  o += '<text x="' + (retX + 8) + '" y="' + (lowerY - 6) + '" font-size="10" fill="#5b9bd5">return</text>';
  dists.forEach(function (d, di) {
    // the master is at the bottom, next to the heat source, the sub distributors above it
    var y = manY0 + (dists.length - 1 - di) * manH;
    var manX1 = portX0 - 14, manX2 = portX0 + nPorts * (portW + portGap) - portGap + 10;
    var fail = atVal(['Valve failure detection distributor ' + d.n, 'Malfunction valve detection dist ' + d.n, 'Malfunction valve detection distributor ' + d.n, 'Valve failure distributor ' + d.n]);
    // supply and return bars, fed from the risers
    o += '<line x1="' + flowX + '" y1="' + (y + 40) + '" x2="' + manX1 + '" y2="' + (y + 40) + '" stroke="#d9534f" stroke-width="6"/>';
    o += '<line x1="' + retX + '" y1="' + (y + 62) + '" x2="' + manX1 + '" y2="' + (y + 62) + '" stroke="#5b9bd5" stroke-width="6"/>';
    o += '<rect x="' + manX1 + '" y="' + (y + 34) + '" width="' + (manX2 - manX1) + '" height="12" rx="4" fill="#d9534f"/>';
    o += '<rect x="' + manX1 + '" y="' + (y + 56) + '" width="' + (manX2 - manX1) + '" height="12" rx="4" fill="#5b9bd5"/>';
    o += '<text x="' + (portX0 + 70) + '" y="' + (y + 24) + '" font-size="14" font-weight="bold">Distributor ' + d.n + ' (' + atEsc(d.name) + ')</text>';
    if (fail !== undefined && fail != 0)
      o += '<text x="' + (portX0 + 70) + '" y="' + (y + 24) + '" font-size="14" font-weight="bold" fill="none">Distributor ' + d.n + ' (' + atEsc(d.name) + ') <tspan fill="#c62828" font-size="13">valve failure ' + atEsc(fail) + '</tspan></text>';
    d.valves.forEach(function (v, vi) {
      if (vi >= nPorts) return;
      var x = portX0 + vi * (portW + portGap);
      var py = y + 72;
      var live = atVal(['Distributor ' + d.n + ' valve ' + v.valve]);
      var title = 'Distributor ' + d.n + ' valve ' + v.valve + ': ';
      var fill = '#f3f3f3', stroke = '#ccc', dash = '', label = '', labelColor = '#bbb', used = v.fitted || v.rooms.length;
      if (v.rooms.length) {
        fill = atColor(v.rooms[0]); stroke = '#555'; label = v.rooms.join('+'); labelColor = '#222';
        title += 'room ' + v.rooms.join(' and ') + (v.fitted ? '' : ', not fitted');
        if (!v.fitted) { stroke = '#c62828'; dash = ' stroke-dasharray="4 3"'; }
      } else if (v.fitted) {
        fill = '#fff'; stroke = '#888'; dash = ' stroke-dasharray="4 3"'; label = 'X'; labelColor = '#555';
        title += 'fitted, not linked to a thermostat';
      } else title += 'not fitted';
      if (live !== undefined) title += ', value ' + live;
      o += '<line x1="' + (x + portW / 2) + '" y1="' + (y + 68) + '" x2="' + (x + portW / 2) + '" y2="' + py + '" stroke="' + (used ? '#888' : '#e3e3e3') + '" stroke-width="3"/>';
      o += '<g><title>' + atEsc(title) + '</title>';
      o += '<rect x="' + x + '" y="' + py + '" width="' + portW + '" height="34" rx="5" fill="' + fill + '" stroke="' + stroke + '" stroke-width="1.5"' + dash + '/>';
      if (v.rooms.length > 1) o += '<rect x="' + (x + portW / 2) + '" y="' + py + '" width="' + (portW / 2) + '" height="34" rx="5" fill="' + atColor(v.rooms[1]) + '" stroke="' + stroke + '" stroke-width="1.5"/>';
      o += '<text x="' + (x + portW / 2) + '" y="' + (py + 14) + '" text-anchor="middle" font-size="12" font-weight="bold" fill="' + labelColor + '">' + atEsc(label || v.valve) + '</text>';
      if (used) o += '<text x="' + (x + portW / 2) + '" y="' + (py + 29) + '" text-anchor="middle" font-size="11" fill="#333">' + (live !== undefined ? atEsc(live) : v.valve) + '</text>';
      if (v.rooms.length > 1 || (v.rooms.length && !v.fitted))
        o += '<circle cx="' + (x + portW - 4) + '" cy="' + (py + 4) + '" r="7" fill="#c62828"/><text x="' + (x + portW - 4) + '" y="' + (py + 8) + '" text-anchor="middle" font-size="11" fill="#fff" font-weight="bold">!</text>';
      o += '</g>';
    });
  });
  // room cards next to the heat source
  rooms.forEach(function (r, i) {
    var x = roomsX + (i % perRow) * (roomW + roomGap), y = lowerY + Math.floor(i / perRow) * (roomH + roomGap);
    var p = 'Room ' + r.n + ' ';
    var t = atVal([p + 'temp']), sp = atVal([p + 'setp']), pct = atVal([p + 'power %', p + 'power perc']);
    var comm = atVal(['Comm space ' + r.letter + ' sec', 'comm space ' + r.letter]);
    var vl = r.valves.map(function (v) { return v.distributor + '.' + v.valve; }).join(' ');
    o += '<g><title>' + atEsc(atRoomTitle(r) + ' (thermostat ' + r.letter + '), valves (distributor.valve): ' + vl) + '</title>';
    o += '<rect x="' + x + '" y="' + y + '" width="' + roomW + '" height="' + roomH + '" rx="6" fill="#fff" stroke="#bbb"/>';
    o += '<rect x="' + x + '" y="' + y + '" width="' + roomW + '" height="22" rx="6" fill="' + atColor(r.letter) + '"/>';
    o += '<text x="' + (x + 10) + '" y="' + (y + 16) + '" font-size="13" font-weight="bold" fill="#222">' + atEsc(r.name ? r.letter + ' ' + r.name : 'Room ' + r.letter) + '</text>';
    if (comm !== undefined) o += '<circle cx="' + (x + roomW - 12) + '" cy="' + (y + 11) + '" r="5" fill="' + (comm >= 3600 ? '#c62828' : comm > 900 ? '#c77700' : '#2a7d2a') + '"/>';
    o += '<text x="' + (x + 10) + '" y="' + (y + 42) + '" font-size="13">' + atEsc(atFmt(t, ' °C')) + ' <tspan fill="#777">/ ' + atEsc(atFmt(sp, ' °C')) + '</tspan></text>';
    o += '<text x="' + (x + 10) + '" y="' + (y + 60) + '" font-size="12" fill="#555">power ' + atEsc(atFmt(pct, ' %')) + '</text>';
    o += '<text x="' + (x + 10) + '" y="' + (y + 76) + '" font-size="11" fill="#777">valves ' + atEsc(vl || '–') + '</text>';
    o += '</g>';
  });
  o += '</svg>';
  box.innerHTML = o;
}

function atRender() {
  atDrawSvg();
}


// ---- DemandFlow / QualityFlow system overview (landing page): fan, plenum, twelve valves and their rooms ----
// Keys are status labels or normalized names (api_normalize), both forms listed where they differ after atNorm().
var dfZones = [
  { n: 1, name: 'Extractor hood', co2: ['Calculated CO2 extractor (ppm)'], pos: ['Calculated pos valve extractor'], flow: ['Calculated Flow extractor hood (m3_h)', 'calculated-flow-vent_m3h'], rh: ['RH extractor (%)', 'rv-extractor_perc'] },
  { n: 2, name: 'Kitchen', co2: ['Calculated CO2 kitchen (ppm)'], pos: ['calculated pos flap kitchen'], flow: ['Calculated Flow kitchen (m3_h)'], rh: ['RH kitchen (%)', 'rv-kitchen_perc'] },
  { n: 3, name: 'Toilet 1', co2: ['Calculated CO2 toilet1 (ppm)'], pos: ['Calculated pos flap toilet 1'], flow: ['Calculated Flow toilet 1 (m3_h)'], rh: ['RH toilet 1 (%)', 'rv-toilet-1_perc'] },
  { n: 4, name: 'Living room 1', co2: ['Calculated CO2 living room 1 (ppm)'], pos: ['Calculated pos flap living room 1'], flow: ['Calculated Flow living room 1 (m3_h)'], rh: ['RH living room 1 (%)', 'rv-living-room-1_perc'] },
  { n: 5, name: 'Living room 2', co2: ['Calculated CO2 living room 2 (ppm)'], pos: ['Calculated pos flap living room 2'], flow: ['Calculated Flow living room 2 (m3_h)'], rh: ['RH living room 2 (%)', 'rv-living-room-2_perc'] },
  { n: 6, name: 'Laundry room', co2: ['Calculated CO2 washroom (ppm)', 'calculated-co2-laundry-room_ppm'], pos: ['Calculated pos flap laundry room'], flow: ['Calculated Flow laundry room (m3_h)'], rh: ['RH laundry room (%)', 'rv-living-room_perc'] },
  { n: 7, name: 'Bathroom 1', co2: ['Calculated CO2 bathroom1 (ppm)'], pos: ['Calculated pos flap bathroom1'], flow: ['Calculated Flow bathroom 1 (m3_h)'], rh: ['RH bathroom 1 (%)', 'rv-bathroom-1_perc'] },
  { n: 8, name: 'Bath 2 + toilet 2', co2: ['Calculated CO2 bath2 + toilet2 (ppm)'], pos: ['Calculated pos valve bath2+toilet2'], flow: ['Calculated Flow bath2+toilet2 (m3_h)'], rh: ['RH bathroom 2 (%)', 'rv-bathroom-2_perc'] },
  { n: 9, name: 'Bedroom 1', co2: ['Calculated CO2 bedroom 1 (ppm)'], pos: ['Calculated pos valve bedroom1', 'calculated-pos-valve-bedroom-1'], flow: ['Calculated Flow bedroom1 (m3_h)', 'calculated-flow-bedroom-1_m3h'], rh: ['RH bedroom 1 (%)', 'rv-bedroom-1_perc'] },
  { n: 10, name: 'Bedroom 2', co2: ['Calculated CO2 bedroom 2 (ppm)'], pos: ['Calculated pos flap bedroom 2'], flow: ['Calculated Flow bedroom 2 (m3_h)'], rh: ['RH bedroom 2 (%)', 'rv-bedroom-2_perc'] },
  { n: 11, name: 'Bedroom 3', co2: ['Calculated CO2 bedroom 3 (ppm)'], pos: ['Calculated pos flap bedroom 3'], flow: ['Calculated Flow bedroom 3 (m3_h)'], rh: ['RH bedroom 3 (%)', 'rv-bedroom-3_perc'] },
  { n: 12, name: 'Bedroom 4', co2: ['Calculated CO2 bedroom 4 (ppm)'], pos: ['Calculated pos damper bedroom 4'], flow: ['Calculated Flow bedroom 4 (m3_h)'], rh: ['RH bedroom 4 (%)', 'rv-bedroom-4_perc'] }
];
// texts of the unit's own status fields (service tool lists)
var dfStatusTexts = ['Normal', 'High kitchen', 'High bathroom', 'High kitchen and bathroom', 'Timer', 'Manual control', 'Measure mode', 'Limited ventilation'];
var dfSettingTexts = ['Eco', 'Comfort', 'Standard'];
var dfFaultTexts = ['none', 'RH sensor', 'CO2 sensor', 'RF communication', 'valve', 'configuration', 'battery', 'PIR not available', 'PIR sensor fault', 'CO2 sensor communication', 'CO2 level out of range', 'CO2 level does not change', 'CO2 sensor error'];
var dfStatusData = null;

function dfVal(names) {
  if (!dfStatusData) return undefined;
  for (var i = 0; i < names.length; i++) {
    var v = dfStatusData[atNorm(names[i])];
    if (v !== undefined && v !== 'not available') return v;
  }
  return undefined;
}
function dfNum(v) { var n = parseFloat(v); return isNaN(n) ? undefined : n; }
function dfEnum(v, texts) { var n = dfNum(v); return n === undefined ? atFmt(v) : (texts[n] !== undefined ? texts[n] : String(v)); }
function dfCo2Color(ppm) {
  if (ppm === undefined) return '#bbb';
  return ppm < 800 ? '#2a7d2a' : ppm < 1200 ? '#c77700' : '#c62828';
}

var dfNames = {};
function dfZoneName(z) { var l = String.fromCharCode(64 + z.n); return dfNames[l] ? dfNames[l] : z.name; }
function dfShowNames(x) {
  dfNames = (x && x.names) ? x.names : {};
  var box = $id('dfNames');
  if (box) {
    var h = '';
    dfZones.forEach(function (z) {
      var l = String.fromCharCode(64 + z.n);
      h += '<label style="display:flex;align-items:center;gap:.4em;"><span style="display:inline-block;min-width:1.4em;padding:0 .3em;height:1.4em;line-height:1.4em;text-align:center;border-radius:4px;background:' + atColor(l) + ';font-weight:bold;">' + z.n + '</span>' +
        '<input type="text" maxlength="23" data-letter="' + l + '" value="' + atEsc(dfNames[l] || '') + '" style="flex:1;" placeholder="' + atEsc(z.name) + '"></label>';
    });
    box.innerHTML = h;
  }
  dfRender();
}

function dfShowStatus(x) {
  dfStatusData = {};
  Object.keys(x).forEach(function (k) { dfStatusData[atNorm(k)] = x[k]; });
  dfRender();
}

function dfStatusLine() {
  var parts = [];
  var st = dfVal(['Operating status']), setp = dfVal(['Setting']), err = dfVal(['Error']), room = dfVal(['CO2 measurement room']);
  if (st !== undefined) parts.push('status ' + dfEnum(st, dfStatusTexts));
  if (setp !== undefined) parts.push('setting ' + dfEnum(setp, dfSettingTexts));
  if (err !== undefined && dfNum(err) !== 0) parts.push('<span style="color:#c62828;font-weight:bold;">fault ' + atEsc(dfEnum(err, dfFaultTexts)) + '</span>');
  if (room !== undefined && dfNum(room) > 0) parts.push('CO2 measured in zone ' + atEsc(room));
  return parts.length ? parts.join(' &middot; ') : 'No DemandFlow values in the status yet.';
}

// SVG: fan unit on top, the plenum below it, six zones on the left and six on the right, each with a
// valve between the room card and the plenum. SVG text only, no template literals or backslashes.
function dfDrawSvg() {
  var box = $id('dfDraw');
  if (!box) return;
  var cardW = 190, cardH = 54, rowGap = 10, valveW = 46, valveH = 34, gapA = 16, gapB = 16, plenumW = 150;
  var cardXl = 10, valveXl = cardXl + cardW + gapA, plenumX = valveXl + valveW + gapB;
  var valveXr = plenumX + plenumW + gapB, cardXr = valveXr + valveW + gapA;
  var W = cardXr + cardW + 10;
  var fanW = 140, fanH = 64, fanY = 8, plenumY = fanY + fanH + 44;
  var rows = 6, plenumH = rows * (cardH + rowGap) - rowGap;
  var H = plenumY + plenumH + 10;
  var o = '<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 ' + W + ' ' + H + '" style="width:100%;max-width:' + W + 'px;height:auto;display:block;margin:0 auto;font-family:sans-serif;">';
  var exh = dfVal(['exhaust fan (%)']), sup = dfVal(['supply fan (%)']), plenum = dfVal(['CO2 plenum (ppm)']), sum = dfVal(['CO2 sum (ppm)']);
  var cx = plenumX + plenumW / 2, fanX = cx - fanW / 2;
  // fan unit (the CVE or HRU the DemandFlow works with) with a rotating symbol, faster with the exhaust percentage
  o += '<rect x="' + fanX + '" y="' + fanY + '" width="' + fanW + '" height="' + fanH + '" rx="8" fill="#f4f4f4" stroke="#888"/>';
  o += '<text x="' + (fanX + 12) + '" y="' + (fanY + 24) + '" font-size="14" font-weight="bold">Fan unit</text>';
  var fl = [];
  if (exh !== undefined) fl.push('exhaust ' + atFmt(exh, ' %'));
  if (sup !== undefined) fl.push('supply ' + atFmt(sup, ' %'));
  fl.forEach(function (t, i) { o += '<text x="' + (fanX + 12) + '" y="' + (fanY + 42 + i * 15) + '" font-size="11" fill="#555">' + atEsc(t) + '</text>'; });
  var fcx = fanX + fanW - 26, fcy = fanY + fanH / 2, spin = dfNum(exh);
  o += '<g transform="translate(' + fcx + ' ' + fcy + ')"><circle r="13" fill="none" stroke="#888" stroke-width="2"/>';
  o += '<g>' + (spin ? '<animateTransform attributeName="transform" type="rotate" from="0" to="360" dur="' + (Math.max(0.4, 4 - spin / 30)) + 's" repeatCount="indefinite"/>' : '');
  for (var b = 0; b < 3; b++) o += '<path d="M0 0 L8 -3 L5 -10 Z" fill="#888" transform="rotate(' + (b * 120) + ')"/>';
  o += '</g></g>';
  // suction duct from the plenum up to the fan
  var d1 = fanY + fanH, d2 = plenumY;
  o += '<rect x="' + (cx - 14) + '" y="' + d1 + '" width="28" height="' + (d2 - d1) + '" fill="#dfe8f3" stroke="#9fb3c8"/>';
  o += '<path d="M' + cx + ' ' + (d1 + 10) + ' l-6 10 l12 0 Z" fill="#5b9bd5"/><path d="M' + cx + ' ' + (d1 + 26) + ' l-6 10 l12 0 Z" fill="#5b9bd5"/>';
  o += '<text x="' + (cx + 20) + '" y="' + (d1 + 26) + '" font-size="10" fill="#5b9bd5">suction</text>';
  // plenum
  o += '<rect x="' + plenumX + '" y="' + plenumY + '" width="' + plenumW + '" height="' + plenumH + '" rx="10" fill="#5b9bd5"/>';
  o += '<text x="' + cx + '" y="' + (plenumY + plenumH / 2 - 10) + '" text-anchor="middle" font-size="15" font-weight="bold" fill="#fff">Plenum</text>';
  if (plenum !== undefined) o += '<text x="' + cx + '" y="' + (plenumY + plenumH / 2 + 12) + '" text-anchor="middle" font-size="13" fill="#fff">CO2 ' + atEsc(atFmt(plenum, ' ppm')) + '</text>';
  if (sum !== undefined) o += '<text x="' + cx + '" y="' + (plenumY + plenumH / 2 + 30) + '" text-anchor="middle" font-size="11" fill="#e4eefa">sum ' + atEsc(atFmt(sum, ' ppm')) + '</text>';
  // zones: 1 to 6 on the left, 7 to 12 on the right
  dfZones.forEach(function (z, i) {
    var left = i < rows, row = i % rows;
    var y = plenumY + row * (cardH + rowGap), ym = y + cardH / 2;
    var cardX = left ? cardXl : cardXr, valveX = left ? valveXl : valveXr;
    var co2 = dfNum(dfVal(z.co2)), pos = dfNum(dfVal(z.pos)), flow = dfNum(dfVal(z.flow)), rh = dfNum(dfVal(z.rh));
    var present = (co2 || pos || flow || rh) ? true : false;
    var stroke = present ? '#555' : '#ccc', textC = present ? '#222' : '#bbb', duct = present ? '#9fb3c8' : '#e3e3e3';
    var letter = String.fromCharCode(64 + z.n);
    var title = dfZoneName(z) + (dfNames[letter] ? ' (' + z.name + ')' : '') + (present ? '' : ': no values') + (pos !== undefined ? ', valve ' + pos : '') + (flow !== undefined ? ', ' + flow + ' m3/h' : '') + (co2 !== undefined ? ', CO2 ' + co2 + ' ppm' : '') + (rh !== undefined ? ', RH ' + rh + ' %' : '');
    o += '<g><title>' + atEsc(title) + '</title>';
    // ducts: card to valve, valve to plenum
    var c1 = left ? cardX + cardW : cardX, v1 = left ? valveX : valveX + valveW, v2 = left ? valveX + valveW : valveX, p1 = left ? plenumX : plenumX + plenumW;
    o += '<line x1="' + c1 + '" y1="' + ym + '" x2="' + v1 + '" y2="' + ym + '" stroke="' + duct + '" stroke-width="5"/>';
    o += '<line x1="' + v2 + '" y1="' + ym + '" x2="' + p1 + '" y2="' + ym + '" stroke="' + duct + '" stroke-width="8"/>';
    // valve box, the fill height follows the position (0 to 100)
    var vy = ym - valveH / 2, open = present && pos !== undefined ? Math.max(0, Math.min(100, pos)) : 0;
    o += '<rect x="' + valveX + '" y="' + vy + '" width="' + valveW + '" height="' + valveH + '" rx="5" fill="#fff" stroke="' + stroke + '" stroke-width="1.5"/>';
    if (open > 0) o += '<rect x="' + (valveX + 2) + '" y="' + (vy + 2 + (valveH - 4) * (1 - open / 100)) + '" width="' + (valveW - 4) + '" height="' + ((valveH - 4) * open / 100) + '" rx="4" fill="#dfe8f3"/>';
    o += '<text x="' + (valveX + valveW / 2) + '" y="' + (vy + 14) + '" text-anchor="middle" font-size="11" font-weight="bold" fill="' + textC + '">' + z.n + '</text>';
    o += '<text x="' + (valveX + valveW / 2) + '" y="' + (vy + 28) + '" text-anchor="middle" font-size="11" fill="' + textC + '">' + (pos !== undefined ? atEsc(pos) : '–') + '</text>';
    // room card: coloured title bar with the name, values below
    o += '<rect x="' + cardX + '" y="' + y + '" width="' + cardW + '" height="' + cardH + '" rx="6" fill="#fff" stroke="' + (present ? '#bbb' : '#e3e3e3') + '"/>';
    o += '<rect x="' + cardX + '" y="' + y + '" width="' + cardW + '" height="22" rx="6" fill="' + (present ? atColor(letter) : '#f3f3f3') + '"/>';
    o += '<text x="' + (cardX + 10) + '" y="' + (y + 16) + '" font-size="12" font-weight="bold" fill="' + textC + '">' + atEsc(dfZoneName(z)) + '</text>';
    var vals = '<tspan font-weight="bold" fill="' + (present ? dfCo2Color(co2) : '#bbb') + '">' + (co2 !== undefined ? atEsc(co2) : '–') + '</tspan> ppm';
    vals += '  <tspan fill="' + textC + '">' + (flow !== undefined ? atEsc(flow) + ' m3/h' : '–') + '</tspan>';
    if (rh !== undefined) vals += '  <tspan fill="#777">RH ' + atEsc(rh) + ' %</tspan>';
    o += '<text x="' + (cardX + 10) + '" y="' + (y + 42) + '" font-size="12" fill="#777">' + vals + '</text>';
    o += '</g>';
  });
  o += '</svg>';
  box.innerHTML = o;
}

function dfRender() {
  if (!$id('dfdash')) return;
  $id('dfStatus').innerHTML = dfStatusLine();
  dfDrawSvg();
}

// A DemandFlow / QualityFlow gets the system overview above the fan controls on the landing page.
// Returns true when the overview is (now) shown. Called by the index page script and when the device type arrives.
function showDfDashIfDemandFlow() {
  var devtype = localStorage.getItem('itho_devtype') || '';
  if (devtype.indexOf('DemandFlow') < 0 && devtype.indexOf('QualityFlow') < 0 && location.hash !== '#dfdemo') return false;
  if ($id('dfdash')) return true;
  if (!$id('sliderdiv')) return false; // not on the landing page
  var main = $id('main');
  main.style.maxWidth = '1200px';
  var hdr = main.querySelector('.header');
  if (hdr) hdr.insertAdjacentHTML('afterend', html_dfdash); else main.insertAdjacentHTML('afterbegin', html_dfdash);
  execScripts(main);
  if (location.hash === '#dfdemo') dfShowStatus(dfDemoStatus());
  return true;
}

// made up values to look at the page without a DemandFlow
function dfDemoStatus() {
  return { 'Operating status': 1, 'Setting': 1, 'exhaust fan (%)': 55, 'CO2 plenum (ppm)': 780, 'CO2 sum (ppm)': 9100, 'Error': 0,
    'Calculated CO2 extractor (ppm)': 650, 'Calculated pos valve extractor': 100, 'Calculated Flow extractor hood (m3_h)': 75,
    'Calculated CO2 kitchen (ppm)': 820, 'calculated pos flap kitchen': 60, 'Calculated Flow kitchen (m3_h)': 40, 'RH kitchen (%)': 48,
    'Calculated CO2 toilet1 (ppm)': 700, 'Calculated pos flap toilet 1': 20, 'Calculated Flow toilet 1 (m3_h)': 10,
    'Calculated CO2 living room 1 (ppm)': 1150, 'Calculated pos flap living room 1': 85, 'Calculated Flow living room 1 (m3_h)': 55, 'RH living room 1 (%)': 45,
    'Calculated CO2 bathroom1 (ppm)': 600, 'Calculated pos flap bathroom1': 30, 'Calculated Flow bathroom 1 (m3_h)': 25, 'RH bathroom 1 (%)': 71,
    'Calculated CO2 bedroom 1 (ppm)': 1350, 'Calculated pos valve bedroom1': 100, 'Calculated Flow bedroom1 (m3_h)': 35, 'RH bedroom 1 (%)': 52,
    'Calculated CO2 bedroom 2 (ppm)': 560, 'Calculated pos flap bedroom 2': 15, 'Calculated Flow bedroom 2 (m3_h)': 12 };
}

// ---- HRU system overview: heat exchanger, four air flows, fans, bypass. Shared by the add-on's landing page
// and the Home Assistant card (keep both copies the same). Keys are status labels; api_normalize names match
// too because everything but letters and digits is dropped before comparing.
var hruKeys = {
  outdoor: ['Outdoor temp (°C)', 'Measured outside temperature (°C)', 'Outside temperature (°C)'],
  supply: ['Supply temp (°C)', 'Temp of supply air (°C)', 'Inlet temperature (°C)'],
  extract: ['Temperature of the extracted air (°C)'],
  exhaust: ['Temperature of the blown out air of the house (°C)', 'Air discharge temperature (°C)'],
  // HRU 350 and HRU ECO: two sensors, both behind the exchanger (supply to the house, exhaust to outside)
  exhaust2: ['Exhaust temp (°C)', 'Temp of exhaust air (°C)'],
  room: ['Room temp (°C)'],
  supRpm: ['Supply fan actual (RPM)', 'Supply actual (rpm)', 'Supply fan (RPM)', 'Supply fan speed (rpm)'],
  exhRpm: ['Exhaust fan actual (RPM)', 'Drain actual (rpm)', 'Exhaust fan (RPM)', 'Drain fan speed (rpm)'],
  rpm: ['RPM of the motor (rpm)', 'Actual speed (rpm)'],
  supFlow: ['The flow of the inflated air (M3/h)'],
  exhFlow: ['The flow of the blown air (m3/h)'],
  speed: ['Requested fanspeed (%)', 'Requested speed (%)', 'Relative fanspeed (%)', 'Ventilation setpoint (%)'],
  balance: ['Balance (%)'],
  bypassPct: ['Current bypass share (%)'],
  // HRU 250-300: reads 100 during heat recovery and 0 during summer bypass (issue 411)
  bypassInv: ['Percentage that the bypass valve is open (%)'],
  mixed: ['Measured temperature of mixed outside air (°C)'],
  bypassPos: ['Bypass position', 'Bypass position (pulse)'],
  frost: ['Frost status'],
  status: ['Status'],
  frostValve: ['Position of frost valve (%)', 'Number of steps the frost valve is open (steps)', 'Valve position', 'Valve position (pulse)'],
  filter: ['Airfilter counter', 'Air filter counter', 'Filter use counter (hour)'],
  co2: ['Highest received CO2 value (Ppm)', 'Highest measured CO2 (ppm)', 'Max. CO2 level (ppm)'],
  rh: ['Highest received RH value (%RH)', 'Highest measured RH (%)', 'Max. RH level (%)'],
  aq: ['Air Quality (%)'],
  timer: ['Remaining override timer (Sec)'],
  fault: ['Global fault code', 'Error number', 'Error'],
  // only filled from RF, see hruFromRf()
  supPct: ['Supply fan (%)'],
  exhPct: ['Exhaust fan (%)'],
  rfCo2: ['CO2 (ppm)'],
  rhIn: ['Indoor humidity (%)'],
  rhOut: ['Outdoor humidity (%)'],
  preHeat: ['Pre heater (%)'],
  postHeat: ['Post heater (%)'],
  rfFault: ['RF internal fault'],
  filterDirty: ['RF filter dirty'],
  filterDays: ['RF filter remaining (days)']
};

// The status a heat recovery unit sends over RF (HRU 400, Orcon WTW), translated to keys of hruKeys.
// Returns null when the values are not those of a heat recovery unit (no supply temperature).
function hruFromRf(d) {
  var x = {};
  Object.keys(d || {}).forEach(function (k) { x[String(k).toLowerCase().replace(/[^a-z0-9]/g, '')] = d[k]; });
  // a percentage is "... (%)" in the full labels and "..._perc" in the normalized ones
  var n = function (k) { var v = x[k] !== undefined ? x[k] : x[k.replace(/perc$/, '')]; if (v === undefined || v === null || v === '' || isNaN(Number(v))) return undefined; return Number(v); };
  var outdoor = n('outdoortempc'), supply = n('supplytempc'), indoor = n('indoortempc'), exhaust = n('exhausttempc');
  if (supply === undefined || (outdoor === undefined && exhaust === undefined && indoor === undefined)) return null;
  var exhPct = n('exhfanspeedperc'), supPct = n('infanspeedperc'), spd = n('speedstatus');
  var supFlow = n('inflowlsec'), exhFlow = n('exhflowlsec'), rem = n('remainingtimemin');
  var o = {
    'Outdoor temp (°C)': outdoor, 'Supply temp (°C)': supply,
    'Temperature of the extracted air (°C)': indoor, 'Air discharge temperature (°C)': exhaust,
    // Itho units send 0 as fan speed in the long status, the real speed is in the short one
    'Requested speed (%)': exhPct ? exhPct : supPct ? supPct : spd,
    'Supply fan (%)': supPct ? supPct : undefined, 'Exhaust fan (%)': exhPct ? exhPct : undefined,
    // l/s to m3/h
    'The flow of the inflated air (M3/h)': supFlow === undefined ? undefined : supFlow * 3.6,
    'The flow of the blown air (m3/h)': exhFlow === undefined ? undefined : exhFlow * 3.6,
    'Current bypass share (%)': n('bypassposperc'),
    'Remaining override timer (Sec)': rem ? rem * 60 : undefined,
    'Air Quality (%)': n('airqualityperc'), 'CO2 (ppm)': n('co2levelppm'),
    'Indoor humidity (%)': n('indoorhumidityperc'), 'Outdoor humidity (%)': n('outdoorhumidityperc'),
    'Pre heater (%)': n('preheatperc'), 'Post heater (%)': n('postheatperc'),
    'Frost status': n('frostcycle'), 'RF internal fault': n('internalfault'), 'RF filter dirty': n('filterdirty'),
    'RF filter remaining (days)': n('filterremainingdays')
  };
  Object.keys(o).forEach(function (k) { if (o[k] === undefined) delete o[k]; });
  return o;
}

// status: object with the status keys. Returns { any, pills, svg, tiles } as HTML strings.
function hruBuild(status) {
  var norm = function (k) { return String(k).toLowerCase().replace(/[^a-z0-9]/g, ''); };
  var esc = function (t) { return String(t).replace(/&/g, '&amp;').replace(/</g, '&lt;').replace(/"/g, '&quot;'); };
  var x = {};
  Object.keys(status || {}).forEach(function (k) { x[norm(k)] = status[k]; });
  var num = function (name) {
    var keys = hruKeys[name];
    for (var i = 0; i < keys.length; i++) {
      var v = x[norm(keys[i])];
      if (v === undefined || v === null || v === '' || v === 'not available') continue;
      var n = Number(v);
      if (!isNaN(n)) return n;
    }
    return undefined;
  };
  var r1 = function (n) { return Math.round(n * 10) / 10; };
  var temp = function (n) { return n === undefined ? '' : r1(n) + ' °C'; };
  var outdoor = num('outdoor'), supply = num('supply'), extract = num('extract'), exhaust = num('exhaust');
  var supRpm = num('supRpm'), exhRpm = num('exhRpm'), rpm = num('rpm'), supFlow = num('supFlow'), exhFlow = num('exhFlow');
  var speed = num('speed'), bypassPct = num('bypassPct'), bypassPos = num('bypassPos'), frost = num('frost'), frostValve = num('frostValve');
  var timer = num('timer'), fault = num('fault'), supPct = num('supPct'), exhPct = num('exhPct');
  var room = num('room'), exhaust2 = num('exhaust2'), bypassInv = num('bypassInv');
  if (exhaust2 !== undefined) {
    exhaust = exhaust2;
    // these units repeat their two sensors as outdoor and room temperature: not measured there
    if (outdoor === supply || outdoor === exhaust2) outdoor = undefined;
    if (room === supply || room === exhaust2) room = undefined;
    // status 1 to 4 are the steps of the frost protection
    var st = num('status');
    if (st >= 1 && st <= 4) frost = st;
  }
  if (bypassInv !== undefined) {
    if (bypassPct === undefined) bypassPct = Math.max(0, Math.min(100, 100 - bypassInv));
    // an HRU 250-300 without these sensors reports fixed values; the outdoor air is then only
    // measured behind the frost valve (-327.68 = no sensor)
    if (supply === 22 && outdoor === 10 && exhaust === 10) {
      supply = outdoor = exhaust = undefined;
      var mixed = num('mixed');
      if (mixed > -100 && mixed < 100) outdoor = mixed;
    }
  }
  if (speed < 0) speed = undefined;
  var any = [outdoor, supply, extract, exhaust, supRpm, exhRpm, rpm, speed].some(function (v) { return v !== undefined; });
  var bypassKnown = bypassPct !== undefined || bypassPos !== undefined;
  var bypassOpen = (bypassPct || 0) > 0 || (bypassPos || 0) > 0;
  // fan activity: rpm when known, else the requested speed
  var supAct = supRpm !== undefined ? supRpm : rpm !== undefined ? rpm : supFlow !== undefined ? supFlow : supPct !== undefined ? supPct : speed;
  var exhAct = exhRpm !== undefined ? exhRpm : rpm !== undefined ? rpm : exhFlow !== undefined ? exhFlow : exhPct !== undefined ? exhPct : speed;
  var supOn = supAct === undefined || supAct > 0, exhOn = exhAct === undefined || exhAct > 0;
  var dur = function (rpmVal) { return rpmVal === undefined ? 2 : Math.max(0.5, Math.min(4, 3000 / Math.max(rpmVal, 1))); };
  var fanLabel = function (r, f, p) { return r !== undefined ? Math.round(r) + ' rpm' : f !== undefined ? Math.round(f) + ' m3/h' : rpm !== undefined ? Math.round(rpm) + ' rpm' : p !== undefined ? Math.round(p) + ' %' : ''; };
  // heat recovery of the supply side, only with a meaningful temperature difference and the bypass closed
  var rec;
  if (outdoor !== undefined && supply !== undefined && extract !== undefined && Math.abs(extract - outdoor) >= 3 && !bypassOpen) {
    rec = Math.round((supply - outdoor) / (extract - outdoor) * 100);
    if (rec < 0 || rec > 100) rec = undefined;
  }

  var pills = '';
  if (speed !== undefined) pills += '<span class="hru-pill on">Speed ' + Math.round(speed) + ' %</span>';
  if (timer) pills += '<span class="hru-pill warm">Timer ' + (timer >= 90 ? Math.round(timer / 60) + ' min' : Math.round(timer) + ' s') + '</span>';
  if (bypassOpen) pills += '<span class="hru-pill warm">Bypass open</span>';
  if (frost) pills += '<span class="hru-pill on">Frost protection</span>';
  if (fault) pills += '<span class="hru-pill alert">Fault ' + esc(fault) + '</span>';
  if (num('rfFault')) pills += '<span class="hru-pill alert">Internal fault</span>';
  if (num('filterDirty')) pills += '<span class="hru-pill warm">Filter dirty</span>';

  var cold = '#3b82c4', coldBg = '#bcd7ee', warm = '#d9534f', warmBg = '#f2c4b3', off = '#bbb', offBg = '#e6e6e6';
  var o = '<svg class="hru-svg" viewBox="0 0 760 320" xmlns="http://www.w3.org/2000/svg">';
  o += '<rect class="hru-out" x="4" y="8" width="170" height="304" rx="10"/><text x="16" y="30" font-size="13" font-weight="bold">Outside</text>';
  o += '<rect class="hru-in" x="586" y="8" width="170" height="304" rx="10"/><text x="598" y="30" font-size="13" font-weight="bold">House</text>';
  o += '<rect class="hru-unit" x="214" y="30" width="332" height="264" rx="12"/>';
  // fresh air: bottom left to top right. Extract air: bottom right to top left. With the bypass open the
  // extract air passes under the exchanger instead of through it.
  var fresh = 'M40 232 H300 L460 98 H720', used = bypassOpen ? 'M720 232 H510 C510 286 250 286 250 232 L250 98 H40' : 'M720 232 H460 L300 98 H40';
  o += '<path d="' + fresh + '" fill="none" stroke="' + (supOn ? coldBg : offBg) + '" stroke-width="18" stroke-linejoin="round"/>';
  o += '<path d="' + used + '" fill="none" stroke="' + (exhOn ? warmBg : offBg) + '" stroke-width="18" stroke-linejoin="round"/>';
  o += '<path' + (supOn ? ' class="hru-flow"' : '') + ' d="' + fresh + '" fill="none" stroke="' + (supOn ? cold : off) + '" stroke-width="3" stroke-dasharray="6 6" stroke-linejoin="round"/>';
  o += '<path' + (exhOn ? ' class="hru-flow"' : '') + ' d="' + used + '" fill="none" stroke="' + (exhOn ? warm : off) + '" stroke-width="3" stroke-dasharray="6 6" stroke-linejoin="round"/>';
  if (bypassKnown && !bypassOpen) o += '<path d="M250 241 C250 286 510 286 510 241" fill="none" stroke="#aaa" stroke-width="5" stroke-dasharray="2 6"/>';
  // heat exchanger
  o += '<polygon class="hru-hx" points="380,62 483,165 380,268 277,165"' + (bypassOpen ? ' opacity=".55"' : '') + '/>';
  o += '<g stroke="#bbb" stroke-width="1"><line x1="330" y1="115" x2="430" y2="215"/><line x1="355" y1="90" x2="455" y2="190"/><line x1="305" y1="140" x2="405" y2="240"/></g>';
  o += '<text x="380" y="' + (rec !== undefined ? 161 : 169) + '" text-anchor="middle" font-size="12" font-weight="bold" class="hru-dark">Heat exchanger</text>';
  if (rec !== undefined) o += '<text x="380" y="179" text-anchor="middle" font-size="13" style="fill:#2a7d2a">recovery ' + rec + ' %</text>';
  if (bypassKnown) o += '<text x="380" y="' + (bypassOpen ? 306 : 288) + '" text-anchor="middle" class="hru-lbl">bypass ' + (bypassOpen ? 'open' : 'closed') + (bypassPct !== undefined ? ' (' + Math.round(bypassPct) + ' %)' : bypassPos ? ' (position ' + esc(bypassPos) + ')' : '') + '</text>';
  // fans: blades drawn around the centre, turned with animateTransform
  var fan = function (cx, on, act, name, label) {
    var f = '<g transform="translate(' + cx + ' 98)"><circle class="hru-fanc" r="17"/><g>';
    if (on) f += '<animateTransform attributeName="transform" type="rotate" from="0" to="360" dur="' + dur(act) + 's" repeatCount="indefinite"/>';
    for (var b = 0; b < 3; b++) f += '<path d="M0 0 L10 -4 L5 -13 Z" class="hru-blade" transform="rotate(' + (b * 120) + ')"/>';
    f += '</g></g><text x="' + cx + '" y="58" text-anchor="middle" class="hru-lbl">' + name + '</text>';
    if (label) f += '<text x="' + cx + '" y="73" text-anchor="middle" font-size="12">' + label + '</text>';
    return f;
  };
  o += fan(505, supOn, supAct === speed ? undefined : supAct, 'supply fan', fanLabel(supRpm, supFlow, supPct));
  o += fan(255, exhOn, exhAct === speed ? undefined : exhAct, 'exhaust fan', fanLabel(exhRpm, exhFlow, exhPct));
  // frost valve on the outdoor air inlet
  if (frostValve !== undefined || frost !== undefined) {
    o += '<rect x="186" y="220" width="16" height="24" rx="3" fill="' + (frost ? '#bfdbfe' : '#fff') + '" stroke="' + cold + '" stroke-width="1.5"/>';
    o += '<text x="194" y="260" text-anchor="middle" class="hru-lbl">frost' + (frostValve !== undefined ? ' ' + Math.round(frostValve) : '') + '</text>';
  }
  var side = function (xp, anchor, y, name, val) {
    if (val === '') return '';
    return '<text x="' + xp + '" y="' + y + '" text-anchor="' + anchor + '" class="hru-lbl">' + name + '</text><text x="' + xp + '" y="' + (y + 18) + '" text-anchor="' + anchor + '" font-size="15" font-weight="bold">' + val + '</text>';
  };
  o += side(16, 'start', 200, 'outdoor air in', temp(outdoor));
  o += side(16, 'start', 66, 'exhaust air out', temp(exhaust));
  o += side(744, 'end', 66, 'supply to house', temp(supply));
  o += side(744, 'end', 200, 'extract from house', temp(extract));
  o += '</svg>';

  var tile = function (k, v, unit) { return v === undefined ? '' : '<div class="hru-tile"><div class="k">' + k + '</div><div class="v">' + esc(v) + (unit ? '<small>' + unit + '</small>' : '') + '</div></div>'; };
  var co2 = num('co2'), rh = num('rh'), aq = num('aq'), balance = num('balance'), filter = num('filter');
  var tiles = tile('Room temperature', room === undefined ? undefined : r1(room), '°C') + tile('Highest CO2', co2 ? Math.round(co2) : undefined, 'ppm') +
    tile('Highest humidity', rh && rh <= 100 ? Math.round(rh) : undefined, '%') + tile('Air quality', aq === undefined ? undefined : Math.round(aq), '%') +
    tile('Balance', balance === undefined ? undefined : Math.round(balance), '%') + tile('Filter counter', filter === undefined ? undefined : Math.round(filter), '');
  var rfCo2 = num('rfCo2'), rhIn = num('rhIn'), rhOut = num('rhOut'), preHeat = num('preHeat'), postHeat = num('postHeat');
  tiles += tile('CO2', rfCo2 ? Math.round(rfCo2) : undefined, 'ppm') + tile('Indoor humidity', rhIn === undefined ? undefined : Math.round(rhIn), '%') +
    tile('Outdoor humidity', rhOut === undefined ? undefined : Math.round(rhOut), '%') +
    tile('Pre heater', preHeat === undefined ? undefined : Math.round(preHeat), '%') + tile('Post heater', postHeat === undefined ? undefined : Math.round(postHeat), '%') +
    tile('Filter remaining', num('filterDays'), 'days');
  return { any: any, pills: pills, svg: o, tiles: tiles };
}

var hruLast = '';
var hruRfRetry = null;
function hruShowStatus(x) {
  if (!$id('hrudash')) return;
  var r = hruBuild(x);
  $id('hruPills').innerHTML = r.pills;
  $id('hruEmpty').classList.toggle('hidden', r.any);
  // redraw only on a change, so the fan and flow animations keep running
  if (r.svg !== hruLast) { hruLast = r.svg; $id('hruDraw').innerHTML = r.any ? r.svg : ''; }
  $id('hruTiles').innerHTML = r.any ? r.tiles : '';
}

// A heat recovery unit gets the system overview above the fan controls on the landing page.
// Returns true when the overview is (now) shown. Called by the index page script and when the device type arrives.
// The HRU ECO 200 reports itself as CVE-SilentExtPlus, the HRU ECO 150 as CVE-SilentExt.
function hruIsHru(devtype) {
  return devtype.indexOf('HRU') >= 0 || devtype === 'CVE-SilentExtPlus' || devtype === 'CVE-SilentExt';
}

// Status of a heat recovery unit heard over RF (hruFromRf), null when there is none. Then the overview is
// drawn from the tracked RF source instead of the I2C status.
var hruRfData = null;

function showHruDashIfHru() {
  var devtype = localStorage.getItem('itho_devtype') || '';
  if (!hruIsHru(devtype) && location.hash !== '#hrudemo' && !hruRfData) {
    // no unit on I2C: ask for the tracked RF sources, the reply shows the overview when one is a heat recovery unit
    if ($id('sliderdiv') && !$id('hrudash')) websock_send('{"rfstatustracked":true}');
    return false;
  }
  if ($id('hrudash')) return true;
  if (!$id('sliderdiv')) return false; // not on the landing page
  var main = $id('main');
  var hdr = main.querySelector('.header');
  hruLast = '';
  if (hdr) hdr.insertAdjacentHTML('afterend', html_hrudash); else main.insertAdjacentHTML('afterbegin', html_hrudash);
  execScripts(main);
  if (location.hash === '#hrudemo') hruShowStatus(hruDemoStatus());
  else if (hruRfData) hruShowStatus(hruRfData);
  return true;
}

// Adding or removing a demo hash (#hrudemo, #dfdemo, #wpudemo) in the address bar does not reload the
// page: rebuild the landing page so the demo shows, or goes away again.
window.addEventListener('hashchange', function (e) {
  var demo = /#(hru|df|wpu)demo/;
  if ((demo.test(e.newURL || '') || demo.test(e.oldURL || '')) && $id('main')) update_page('index');
});

// made up values to look at the page without a heat recovery unit (bypass open, HRU 250-300 keys: 0 = open)
function hruDemoStatus() {
  return { 'Measured outside temperature (°C)': 16.4, 'Inlet temperature (°C)': 17.1, 'Temperature of the extracted air (°C)': 24.6,
    'Temperature of the blown out air of the house (°C)': 24.2, 'The flow of the inflated air (M3/h)': 180, 'The flow of the blown air (m3/h)': 176,
    'Relative fanspeed (%)': 60, 'RPM of the motor (rpm)': 1650, 'Percentage that the bypass valve is open (%)': 0,
    'Number of steps the frost valve is open (steps)': 0, 'Highest measured RH (%)': 61, 'Highest measured CO2 (ppm)': 840, 'Error number': 0 };
}

// An Autotemp gets the system overview instead of the fan controls on the landing page.
// Returns true when the overview is (now) shown. Called by the index page script and when the device type arrives.
function showAutotempDashIfAutotemp() {
  var devtype = localStorage.getItem('itho_devtype') || '';
  if (devtype.indexOf('AutoTemp') < 0) return false;
  if ($id('atdash')) return true;
  if (!$id('sliderdiv')) return false; // not on the landing page
  var main = $id('main');
  main.innerHTML = '';
  main.style.maxWidth = '1200px';
  main.insertAdjacentHTML('beforeend', html_autotempdash);
  execScripts(main);
  return true;
}

// Landing page buttons in remote mode: framed, with the remote they send through in the frame's title
function addvRemoteInterface(remtype, remname) {
  var elem = $id('reminterface');
  if (!elem) return;
  elem.innerHTML = '';
  var devtype = localStorage.getItem('itho_devtype') || '';
  var remfunc = (devtype === 'HRU 250-300') ? 1 : 2;
  var frame = document.createElement('fieldset');
  frame.style.cssText = 'border:1px solid #bbb;border-radius:12px;padding:0 1.2em 1.4em 1.2em;margin:2em 0 0 0;';
  var legend = document.createElement('legend');
  legend.style.cssText = 'color:#555;padding:0 .5em;font-size:.9em;';
  legend.textContent = (remfunc == 1 ? 'remote 0' : 'virtual remote 0') + (remname ? ' (' + remname + ')' : '');
  frame.appendChild(legend);
  elem.appendChild(frame);
  addRemoteButtons(frame, remfunc, remtype, 0, true);
}

function buildHtmlTablePlain(table, jsonVar) {
  if (!jsonVar || jsonVar.length === 0) return;
  var columns = [];
  var thead = document.createElement('thead');
  var headerTr = document.createElement('tr');

  for (var key in jsonVar[0]) {
    columns.push(key);
    var th = document.createElement('th');
    th.innerHTML = key;
    headerTr.appendChild(th);
  }

  thead.appendChild(headerTr);

  var tbody = document.createElement('tbody');
  for (var i = 0; i < jsonVar.length; i++) {
    var row = document.createElement('tr');
    for (var colIndex = 0; colIndex < columns.length; colIndex++) {
      var cellValue = jsonVar[i][columns[colIndex]];
      if (cellValue == null) cellValue = "";
      var td = document.createElement('td');
      td.innerHTML = cellValue;
      row.appendChild(td);
    }
    tbody.appendChild(row);
  }

  table.appendChild(thead);
  table.appendChild(tbody);
}


function formatCapabilities(JSONObj) {
  var str = '';
  if (JSONObj != null) {
    for (let value in JSONObj) {
      if (JSONObj.hasOwnProperty(value)) {
        str += value + ':' + JSONObj[value];
        if (value != Object.keys(JSONObj).pop()) str += ', ';
      }
    }
  }
  return str;
}

// Itho Spider thermostats (remotes with the thermostat capability): current values + setpoint input.
// Rows are created once and then only their value cells are updated, so typing is not interrupted.
function updateSpiderTable(rems) {
  var tbl = $id('SpiderTable');
  if (!tbl) return;
  var list = (rems || []).filter(function (r) { return r && r.capabilities && r.capabilities.thermostat; });
  if (list.length === 0) { tbl.innerHTML = ''; return; }
  if (!tbl.querySelector('thead')) {
    tbl.innerHTML = '<thead><tr><th>Slot</th><th>Name</th><th>Room temp</th><th>Setpoint</th><th>Heat demand</th><th>New setpoint</th></tr></thead><tbody></tbody>';
  }
  var body = tbl.querySelector('tbody');
  var deg = ' \u00B0C';
  list.forEach(function (r) {
    var c = r.capabilities, i = r.index, row = $id('spider_row-' + i);
    if (!row) {
      row = document.createElement('tr');
      row.id = 'spider_row-' + i;
      row.innerHTML = '<td>' + i + '</td><td></td><td></td><td></td><td></td>' +
        '<td><input id="spider_sp-' + i + '" type="number" min="5" max="30" step="0.5" style="width:5em"> ' +
        '<button id="spider_set-' + i + '" class="pure-button">Set</button></td>';
      body.appendChild(row);
    }
    row.cells[1].textContent = r.name || '';
    row.cells[2].textContent = c.temp != null ? c.temp + deg : '-';
    var sp = c.setpoint != null ? c.setpoint + deg : '-';
    if (c.setpoint_cmd != null && c.setpoint_cmd !== c.setpoint) sp += ' \u2192 ' + c.setpoint_cmd + deg + ' (waiting for the Spider)';
    row.cells[3].textContent = sp;
    row.cells[4].textContent = c.demand != null ? c.demand + ' %' : '-';
  });
}

function updateRemoteCapabilities(jsonVar) {
  for (const remote of jsonVar) {
    var i = remote["index"] || 0;
    var capsCell = $id('caps-' + i);
    if (capsCell && remote["capabilities"]) {
      capsCell.innerHTML = formatCapabilities(remote["capabilities"]);
    }
  }
}

// Pick a unique source ID for a new SEND remote. Uses the module RF ID's first
// two bytes as the base and searches the third byte for a value that isn't the
// module ID itself and isn't already used by another remote shown on this page,
// so a second/third send remote can't reuse an earlier one. The search starts
// past the address range reserved just above the module ID, keeping generated
// send IDs in their own recognizable range. Returns the ID as "B0,B1,B2" (hex),
// or "empty slot" if the module RF ID field isn't available.
function generateSendRemoteID() {
  var rfIdEl = $id('module_rf_id_str');
  if (!rfIdEl || !rfIdEl.value) return 'empty slot';
  var parts = rfIdEl.value.split(',');
  if (parts.length < 3) return 'empty slot';
  var b0 = parseInt(parts[0], 16) & 0xFF;
  var b1 = parseInt(parts[1], 16) & 0xFF;
  var moduleB2 = parseInt(parts[2], 16) & 0xFF;
  var RESERVED = 12; // address slots reserved just above the module ID
  var hx = hexByte;
  var inUse = function (cand) {
    for (var j = 0; j < remotesCount; j++) {
      var el = $id('id_remote-' + j);
      if (el && el.value.toUpperCase() === cand) return true;
    }
    return false;
  };
  for (var probe = 0; probe < 256; probe++) {
    var b2 = (moduleB2 + 1 + RESERVED + probe) & 0xFF;
    if (b2 === moduleB2) continue;
    var candidate = hx(b0) + ',' + hx(b1) + ',' + hx(b2);
    if (!inUse(candidate)) return candidate;
  }
  return 'empty slot';
}

// RF ID byte as two hex digits: 07, not 7
function hexByte(n) {
  return n.toString(16).toUpperCase().padStart(2, '0');
}

function buildHtmlTableRemotes(table, remfunc, jsonVar) {
  if (!jsonVar || jsonVar.length === 0) return;

  var isWizard = wizardActive;
  var data = isWizard ? jsonVar.slice(0, 1) : jsonVar;

  var thead = document.createElement('thead');
  var headerTr = document.createElement('tr');
  if (!isWizard) {
    var selectTh = document.createElement('th');
    selectTh.innerHTML = 'Select';
    headerTr.appendChild(selectTh);
  }

  for (var key in jsonVar[0]) {
    var append = [];
    if (key === "index") {
      append = ["Index", !isWizard];
    }
    else if (key === "id") {
      append = ["ID", true];
    }
    else if (key === "name") {
      append = ["Name", true];
    }
    else if (key === "remfunc" && (remfunc == 1 || isWizard)) {
      append = ["Remote function", true];
    }
    else if (key === "remtype") {
      append = ["Remote model", true];
    }
    else if (key === "capabilities") {
      append = ["Capabilities", !isWizard];
    }
    if (append[1]) {
      var th = document.createElement('th');
      th.innerHTML = append[0];
      headerTr.appendChild(th);
    }
  }

  thead.appendChild(headerTr);
  table.appendChild(thead);

  var tbody = document.createElement('tbody');
  remotesCount = data.length;

  for (const remote of data) {
    let i = 0;
    if (remote["index"]) i = remote["index"];
    var remtype = 0;
    var remfunction = 0;
    var row = document.createElement('tr');
    if (!isWizard) {
      var selectTd = document.createElement('td');
      selectTd.innerHTML = `<input type='radio' id='option-select_remote-${i}' name='optionsRemotes' onchange='radio("remote",${i})' value='${i}' />`;
      row.appendChild(selectTd);
    }

    for (const key in remote) {
      const value = remote[key];

      if (key === "index") {
        if (!isWizard) {
          var td = document.createElement('td');
          td.innerHTML = value.toString();
          row.appendChild(td);
        }
      }
      else if (key === "id") {
        var cellValue = value.toString();
        if (cellValue == null) cellValue = '';
        cellValue = `${hexByte(value[0])},${hexByte(value[1])},${hexByte(value[2])}`;
        if (cellValue == "00,00,00") cellValue = "empty slot";
        var idval = `id_remote-${i}`;
        var td = document.createElement('td');
        td.innerHTML = `<input type='text' id='${idval}' value='${cellValue}' data-saved-id='${cellValue}'${isWizard ? '' : " readonly=''"} />`;
        row.appendChild(td);
      }
      else if (key === "name") {
        var cellValue = value.toString();
        if (cellValue == null) cellValue = '';
        var idval = `name_remote-${i}`;
        var td = document.createElement('td');
        td.innerHTML = `<input type='text' id='${idval}' value='${cellValue}'${isWizard ? '' : " readonly=''"} />`;
        row.appendChild(td);
      }
      else if (key === "remfunc") {
        remfunction = value;
        if (remfunction != 2 || isWizard) { //do not add remote function is remfunction == virtual remote
          var select = document.createElement('select');
          select.name = remfunction;
          select.id = `func_remote-${i}`;
          select.disabled = !isWizard;
          select.addEventListener('change', function () {
            var idEl = $id('id_remote-' + i);
            if (!idEl) return;
            if (this.value == 5) {
              // Send mode: restore this remote's own saved ID so toggling the
              // function away and back doesn't lose it (issue #376). A brand-new
              // remote has no saved ID, so generate a fresh unique one. Never
              // reuse the module RF ID here — every send remote needs its own ID.
              var saved = idEl.dataset.savedId;
              idEl.value = (saved && saved !== 'empty slot' && saved !== '0,0,0' && saved !== '') ? saved : generateSendRemoteID();
            } else {
              // Receive/Monitor: remember the current ID so switching back to Send
              // restores it, then show empty.
              if (idEl.value !== 'empty slot' && idEl.value !== '0,0,0' && idEl.value !== '') {
                idEl.dataset.savedId = idEl.value;
              }
              idEl.value = 'empty slot';
            }
          });
          for (const item of remfuncs) {
            var option = document.createElement('option');
            option.value = item[1];
            option.text = item[0];
            if (item[1] == remfunction) {
              option.selected = true;
              remtype = remfunction;
            }
            select.appendChild(option);
          }
          var td = document.createElement('td');
          td.appendChild(select);
          row.appendChild(td);
        }
      }
      else if (key === "remtype") {
        var cellValue = value;
        var select = document.createElement('select');
        select.name = cellValue;
        select.id = `type_remote-${i}`;
        select.disabled = !isWizard;
        var wizardHru = isWizard && wizardDeviceCategory === 'hru250_300';
        for (const item of remtypes) {
          if (wizardHru && item[1] !== 0x22F1 && item[1] !== 0x22F3) continue;
          if (remfunc == 2 && remtypesRfOnly.includes(item[1]) && item[1] != cellValue) continue;
          var option = document.createElement('option');
          option.value = item[1];
          option.text = item[0];
          if (item[1] == cellValue) {
            option.selected = true;
            remtype = cellValue;
          }
          select.appendChild(option);
        }
        var td = document.createElement('td');
        td.appendChild(select);
        row.appendChild(td);
      }
      else if (key === "capabilities") {
        if (!isWizard) {
          var td = document.createElement('td');
          if (remfunction == 2 || remfunction == 5) {
            addRemoteButtons(td, remfunc, remtype, i, false);
            if (remfunction == 5 && (remtype == 0x1298 || remtype == 0x6711)) {
              td.insertAdjacentHTML('beforeend', `<br><input type="number" id="co2val-${i}" min="0" max="10000" placeholder="CO2 ppm" style="width:90px;margin-top:4px;"> <button id="button_sendco2-${i}" class="pure-button">Send CO2</button>`);
              td.insertAdjacentHTML('beforeend', `<br><span style="font-size:0.85em;">Demand: <span id="demandlabel-${i}">0</span>/200</span><input type="range" id="demandval-${i}" min="0" max="200" value="0" style="width:150px;" oninput="$id('demandlabel-'+${i}).textContent=this.value" onchange="websock_send(JSON.stringify({rfdemand:parseInt(this.value),rfremoteindex:${i}}))">`);

            }
            if (remfunction == 5) {
              var curPower = remote["tx_power"] || 0;
              td.insertAdjacentHTML('beforeend',
                `<br><span style="font-size:0.85em;">TX Power: </span>` +
                `<select id="txpower-${i}" style="font-size:0.85em;">` +
                `<option value="0"${curPower==0?' selected':''}>Auto (by device type)</option>` +
                `<option value="3"${curPower==3?' selected':''}>-30 dBm (min)</option>` +
                `<option value="38"${curPower==38?' selected':''}>-15 dBm</option>` +
                `<option value="81"${curPower==81?' selected':''}>-10 dBm</option>` +
                `<option value="52"${curPower==52?' selected':''}>-6 dBm</option>` +
                `<option value="96"${curPower==96?' selected':''}>0 dBm</option>` +
                `<option value="132"${curPower==132?' selected':''}>+5 dBm</option>` +
                `<option value="197"${curPower==197?' selected':''}>+7 dBm</option>` +
                `<option value="192"${curPower==192?' selected':''}>+10 dBm (max)</option>` +
                `</select>`);
            }
          }
          else {
            td.id = `caps-${i}`;
            td.innerHTML = formatCapabilities(value);
          }
          row.appendChild(td);
        }
      }
      tbody.appendChild(row);
    }
  }
  table.appendChild(tbody);
  // TX power dropdowns disabled until remote is selected
  if (!isWizard) {
    $qa('[id^=txpower-]').forEach(function (el) { el.disabled = true; });
  }
}

function buildHtmlStatusTable(table, jsonVar) {
  var thead = document.createElement('thead');
  var headerTr = document.createElement('tr');
  ['Index', 'Label', 'Value'].forEach(function (text) {
    var th = document.createElement('th');
    th.innerHTML = text;
    headerTr.appendChild(th);
  });
  thead.appendChild(headerTr);
  table.appendChild(thead);

  var tbody = document.createElement('tbody');

  Object.entries(jsonVar).forEach(([key, value], index) => {
    var row = document.createElement('tr');
    [index, key, value].forEach(function (text) {
      var td = document.createElement('td');
      td.textContent = text;
      row.appendChild(td);
    });
    tbody.appendChild(row);
  });

  table.appendChild(tbody);
}

function addRowTableIthoSettings(tbody, jsonVar) {
  var i = jsonVar.Index;
  var row = document.createElement('tr');
  var selectTd = document.createElement('td');
  selectTd.className = 'ithoset';
  selectTd.style.textAlign = 'center';
  selectTd.style.verticalAlign = 'middle';
  selectTd.innerHTML = `<input type='radio' id='option-select_ithoset-${i}' name='options-ithoset' onchange='radio("ithoset",${i})' value='${i}' />`;
  row.appendChild(selectTd);
  for (var key in jsonVar) {
    if (key == "update") { continue; }
    if (key == "loop") { continue; }
    var td = document.createElement('td');
    td.className = 'ithoset';
    if (jsonVar[key] == null) {
      td.id = key + '-' + i;
      td.innerHTML = "<div style='margin: auto;' class='dot-elastic'></div>";
    }
    else {
      td.innerHTML = jsonVar[key];
    }
    row.appendChild(td);
  }
  var updTd = document.createElement('td');
  updTd.className = 'ithoset';
  updTd.innerHTML = `<button id='ithosetupdate-${i}' class='pure-button'>Update</button>`;
  row.appendChild(updTd);
  var refTd = document.createElement('td');
  refTd.className = 'ithoset';
  refTd.innerHTML = `<button id='ithosetrefresh-${i}' class='pure-button'>Refresh</button>`;
  row.appendChild(refTd);

  row.dataset.index = i;
  row.dataset.search = String(jsonVar.Description || '').toLowerCase();
  tbody.appendChild(row);
  filterIthoSettings();
}

// Search field above the settings table: show the rows where every typed word
// is part of the description or equals the index. Rows are only hidden, the
// select/update/refresh logic needs all of them in the document.
function filterIthoSettings() {
  var input = $id('settings_filter');
  if (!input) return;
  var words = input.value.toLowerCase().split(' ').filter(Boolean);
  var rows = $qa('#SettingsTable tbody tr');
  var shown = 0;
  rows.forEach(function (row) {
    var match = words.every(function (w) {
      return row.dataset.index === w || row.dataset.search.includes(w);
    });
    row.classList.toggle('hidden', !match);
    if (match) shown++;
  });
  $id('settings_filter_div').classList.toggle('hidden', rows.length === 0);
  $id('settings_filter_count').textContent = words.length ? shown + ' of ' + rows.length + ' settings' : '';
}

function updateRowTableIthoSettings(jsonVar) {
  var i = jsonVar.Index;
  for (var key in jsonVar) {
    if (key == "Current") {
      var el = $id(key + '-' + i);
      if (el) el.innerHTML = `<input type='text' id='name_ithoset-${i}' value='${jsonVar[key]}' readonly='' />`;
    }
    if (key == "Minimum" || key == "Maximum") {
      var el = $id(key + '-' + i);
      if (el) el.innerHTML = jsonVar[key];
    }
  }
}

function addColumnHeader(jsonVar, table, appendRow) {
  var columnSet = [];
  var thead = document.createElement('thead');
  var headerTr = document.createElement('tr');
  var selectTh = document.createElement('th');
  selectTh.className = 'ithoset';
  selectTh.innerHTML = 'Select';
  headerTr.appendChild(selectTh);

  for (var key in jsonVar) {
    if (key == "update") { continue; }
    if (key == "loop") { continue; }
    if (columnSet.indexOf(key) == -1) {
      columnSet.push(key);
      var th = document.createElement('th');
      th.className = 'ithoset';
      th.innerHTML = key;
      headerTr.appendChild(th);
    }
  }
  var spacer1 = document.createElement('th');
  spacer1.className = 'ithoset';
  spacer1.innerHTML = '&nbsp;';
  headerTr.appendChild(spacer1);
  var spacer2 = document.createElement('th');
  spacer2.className = 'ithoset';
  spacer2.innerHTML = '&nbsp;';
  headerTr.appendChild(spacer2);

  thead.appendChild(headerTr);
  if (appendRow) {
    table.appendChild(thead);
  }
  return columnSet;
}

function buildHtmlHADiscTable(ithostatusinfo) {
  const advancedToggleId = "advancedModeToggle";

  // Set default value for device type input field
  document.getElementById("hadevicename").value = ha_dev_name;

  var thead = document.createElement('thead');
  var headerTr = document.createElement('tr');

  var selectAllCb = document.createElement('input');
  selectAllCb.type = 'checkbox';
  selectAllCb.id = 'selectAllStatus';
  var includeTh = document.createElement('th');
  includeTh.appendChild(selectAllCb);
  includeTh.append(' Include');
  headerTr.appendChild(includeTh);

  ['Label', 'HA Name'].forEach(function (text) {
    var th = document.createElement('th');
    th.innerHTML = text;
    headerTr.appendChild(th);
  });
  ['Device Class', 'State Class', 'Value Template', 'Unit of Measurement'].forEach(function (text) {
    var th = document.createElement('th');
    th.className = 'advanced hidden';
    th.innerHTML = text;
    headerTr.appendChild(th);
  });
  thead.appendChild(headerTr);
  $id('HADiscTable').appendChild(thead);

  // Select all / deselect all
  selectAllCb.addEventListener('change', function () {
    var checked = this.checked;
    $qa("#HADiscTable tbody tr td:first-child input[type='checkbox']").forEach(function (cb) { cb.checked = checked; });
  });

  var tbody = document.createElement('tbody');

  // Build table rows from ithostatusinfo
  Object.entries(ithostatusinfo).forEach(([key, value], index) => {
    var row = document.createElement('tr');

    // Include checkbox (default unchecked)
    var includeCheckbox = document.createElement('input');
    includeCheckbox.type = 'checkbox';
    includeCheckbox.checked = false;
    includeCheckbox.dataset.field = 'include';
    includeCheckbox.id = includeCheckbox.name = 'hadisc-include-' + index;
    var includeTd = document.createElement('td');
    includeTd.appendChild(includeCheckbox);
    row.appendChild(includeTd);

    // Label (non-editable)
    var labelTd = document.createElement('td');
    labelTd.textContent = key;
    row.appendChild(labelTd);

    // HA Name (editable, unit of measurement removed)
    const unitMatch = key.match(/\(([^)]+)\)$/);
    const cleanName = key.replace(/\s*\([^)]+\)$/, "");
    var nameInput = document.createElement('input');
    nameInput.type = 'text';
    nameInput.value = cleanName;
    nameInput.placeholder = 'Name';
    nameInput.dataset.field = 'name';
    nameInput.id = nameInput.name = 'hadisc-name-' + index;
    var nameTd = document.createElement('td');
    nameTd.appendChild(nameInput);
    row.appendChild(nameTd);

    // Device Class (editable, advanced)
    var deviceClassInput = document.createElement('input');
    deviceClassInput.type = 'text';
    deviceClassInput.className = 'advanced hidden';
    deviceClassInput.placeholder = 'Device Class';
    deviceClassInput.dataset.field = 'dc';
    deviceClassInput.id = deviceClassInput.name = 'hadisc-dc-' + index;
    var dcTd = document.createElement('td');
    dcTd.className = 'advanced hidden';
    dcTd.appendChild(deviceClassInput);
    row.appendChild(dcTd);

    // State Class (editable, advanced)
    var stateClassInput = document.createElement('input');
    stateClassInput.type = 'text';
    stateClassInput.className = 'advanced hidden';
    stateClassInput.placeholder = 'State Class';
    stateClassInput.dataset.field = 'sc';
    stateClassInput.id = stateClassInput.name = 'hadisc-sc-' + index;
    var scTd = document.createElement('td');
    scTd.className = 'advanced hidden';
    scTd.appendChild(stateClassInput);
    row.appendChild(scTd);

    // Value Template (editable, advanced, retains unit)
    var valueTemplateInput = document.createElement('input');
    valueTemplateInput.type = 'text';
    valueTemplateInput.className = 'advanced hidden';
    valueTemplateInput.placeholder = `{{ value_json['${key}'] }}`;
    valueTemplateInput.value = `{{ value_json['${key}'] }}`;
    valueTemplateInput.dataset.default = `{{ value_json['${key}'] }}`;
    valueTemplateInput.dataset.field = 'vt';
    valueTemplateInput.id = valueTemplateInput.name = 'hadisc-vt-' + index;
    var vtTd = document.createElement('td');
    vtTd.className = 'advanced hidden';
    vtTd.appendChild(valueTemplateInput);
    row.appendChild(vtTd);

    // Unit of Measurement (editable, advanced, pre-filled if present)
    var unitInput = document.createElement('input');
    unitInput.type = 'text';
    unitInput.className = 'advanced hidden';
    unitInput.placeholder = 'Unit of Measurement';
    unitInput.value = unitMatch ? unitMatch[1] : '';
    unitInput.dataset.field = 'um';
    unitInput.id = unitInput.name = 'hadisc-um-' + index;
    var umTd = document.createElement('td');
    umTd.className = 'advanced hidden';
    umTd.appendChild(unitInput);
    row.appendChild(umTd);

    tbody.appendChild(row);
  });

  $id('HADiscTable').appendChild(tbody);

  // Advanced toggle
  $id(advancedToggleId).addEventListener('change', function () {
    var showAdvanced = this.checked;
    $qa('.advanced').forEach(function (el) { el.classList.toggle('hidden', !showAdvanced); });
  });
}

// RF Devices for HA Discovery
var rfDevicesData = [];
var vrDevicesData = [];

// Sensor display names and units
const sensorInfo = {
  lastcmd: { name: 'Last Command', unit: '', deviceClass: '' },
  temp: { name: 'Temperature', unit: '°C', deviceClass: 'temperature' },
  hum: { name: 'Humidity', unit: '%', deviceClass: 'humidity' },
  dewpoint: { name: 'Dew Point', unit: '°C', deviceClass: 'temperature' },
  co2: { name: 'CO2', unit: 'ppm', deviceClass: 'carbon_dioxide' },
  battery: { name: 'Battery', unit: '%', deviceClass: 'battery' },
  pir: { name: 'Motion', unit: '', deviceClass: 'motion' }
};

function buildRFDevicesUI(rfdevices) {
  rfDevicesData = rfdevices || [];
  const container = $id('rfdevices-container');
  container.innerHTML = '';

  if (!rfdevices || rfdevices.length === 0) {
    $id('rfdevices-header').classList.add('hidden');
    return;
  }

  $id('rfdevices-header').classList.remove('hidden');

  rfdevices.forEach((device) => {
    const availableSensors = device.available ? device.available.split(',') : [];
    const availablePresets = device.presets ? device.presets.split(',') : [];
    const allSensors = ['lastcmd', 'temp', 'hum', 'dewpoint', 'co2', 'battery', 'pir'];

    let sensorsHtml = '';
    allSensors.forEach(sensor => {
      const isAvailable = availableSensors.includes(sensor);
      const info = sensorInfo[sensor] || { name: sensor, unit: '' };
      const checkboxId = `rf_${device.idx}_${sensor}`;

      if (isAvailable) {
        sensorsHtml += `
          <div class="rf-sensor-item">
            <input type="checkbox" id="${checkboxId}" data-rfidx="${device.idx}" data-sensor="${sensor}">
            <label for="${checkboxId}">${info.name}</label>
          </div>`;
      } else {
        sensorsHtml += `
          <div class="rf-sensor-item rf-sensor-unavailable">
            <input type="checkbox" id="${checkboxId}" disabled>
            <label for="${checkboxId}">${info.name}</label>
          </div>`;
      }
    });

    // Add fan checkbox if presets are available
    let fanHtml = '';
    if (availablePresets.length > 0) {
      const fanCheckboxId = `rf_${device.idx}_fan`;
      fanHtml = `
        <div class="rf-fan-section">
          <div class="rf-sensor-item rf-fan-item">
            <input type="checkbox" id="${fanCheckboxId}" data-rfidx="${device.idx}" data-fan="true" data-type="${device.type}">
            <label for="${fanCheckboxId}"><strong>Create Fan Device</strong></label>
          </div>
          <div class="rf-presets-info">Presets: ${availablePresets.join(', ')}</div>
        </div>`;
    }

    const deviceHtml = `
      <div class="rf-device-section" data-rfidx="${device.idx}" data-type="${device.type}">
        <div class="rf-device-title">${device.name} (Index: ${device.idx})</div>
        <div class="rf-sensor-list">
          ${sensorsHtml}
        </div>
        ${fanHtml}
      </div>`;

    container.insertAdjacentHTML('beforeend', deviceHtml);
  });
}

function buildVirtualRemotesUI(vrdevices) {
  vrDevicesData = vrdevices || [];
  const container = $id('vrdevices-container');
  container.innerHTML = '';

  if (!vrdevices || vrdevices.length === 0) {
    $id('vrdevices-header').classList.add('hidden');
    return;
  }

  $id('vrdevices-header').classList.remove('hidden');

  vrdevices.forEach((device) => {
    const availablePresets = device.presets ? device.presets.split(',') : [];
    if (availablePresets.length === 0) return;

    const fanCheckboxId = `vr_${device.idx}_fan`;
    const deviceHtml = `
      <div class="rf-device-section" data-vridx="${device.idx}" data-type="${device.type}">
        <div class="rf-device-title">${device.name} (Index: ${device.idx})</div>
        <div class="rf-sensor-item rf-fan-item">
          <input type="checkbox" id="${fanCheckboxId}" data-vridx="${device.idx}" data-fan="true" data-type="${device.type}">
          <label for="${fanCheckboxId}"><strong>Create Fan Device</strong></label>
        </div>
        <div class="rf-presets-info">Presets: ${availablePresets.join(', ')}</div>
      </div>`;

    container.insertAdjacentHTML('beforeend', deviceHtml);
  });
}

function updateStatusTableFromCompactJson(compactJson) {
  ha_dev_name = compactJson.d;
  document.getElementById("hadevicename").value = ha_dev_name;

  const rows = $qa("#HADiscTable tbody tr");
  if (rows.length == 0) return;

  if (compactJson.c && compactJson.c.length > 0) {
    compactJson.c.forEach((component) => {
      const row = rows[component.i];
      if (!row) return;
      var incl = row.querySelector("input[data-field='include']");
      if (incl) incl.checked = true;
      var nameEl = row.querySelector("input[data-field='name']");
      if (nameEl) nameEl.value = component.n;
      if (component.dc) { var el = row.querySelector("input[data-field='dc']"); if (el) el.value = component.dc; }
      if (component.sc) { var el = row.querySelector("input[data-field='sc']"); if (el) el.value = component.sc; }
      if (component.vt) { var el = row.querySelector("input[data-field='vt']"); if (el) el.value = component.vt; }
      if (component.um) { var el = row.querySelector("input[data-field='um']"); if (el) el.value = component.um; }
    });
  }

  // Restore RF device sensor and fan selections
  if (compactJson.rf) {
    compactJson.rf.forEach((rfConfig) => {
      var idx = rfConfig.idx;
      (rfConfig.sensors || []).forEach(s => { var el = $id('rf_' + idx + '_' + s); if (el) el.checked = true; });
      if (rfConfig.fan) { var el = $id('rf_' + idx + '_fan'); if (el) el.checked = true; }
    });
  }

  // Restore virtual remote fan selections
  if (compactJson.vr) {
    compactJson.vr.forEach((vrConfig) => {
      if (vrConfig.fan) { var el = $id('vr_' + vrConfig.idx + '_fan'); if (el) el.checked = true; }
    });
  }
}

function generateCompactJson() {
  const rows = $qa("#HADiscTable tbody tr");
  const components = [];

  rows.forEach(function (row, index) {
    var incl = row.querySelector("input[data-field='include']");
    if (!incl || !incl.checked) return;

    var vtInput = row.querySelector("input[data-field='vt']");
    var nameInput = row.querySelector("input[data-field='name']");
    var component = { i: index, n: nameInput ? nameInput.value : '' };
    var dcInput = row.querySelector("input[data-field='dc']");
    var scInput = row.querySelector("input[data-field='sc']");
    var dc = dcInput ? dcInput.value : '';
    var sc = scInput ? scInput.value : '';
    var vt = vtInput ? vtInput.value : '';
    var umInput = row.querySelector("input[data-field='um']");
    var um = umInput ? umInput.value : '';
    if (dc) component.dc = dc;
    if (sc) component.sc = sc;
    if (vt && vtInput && vt !== vtInput.dataset.default) component.vt = vt;
    if (um) component.um = um;
    components.push(component);
  });

  // Collect RF device sensor and fan selections
  const rfSelections = [];
  rfDevicesData.forEach(device => {
    var sensors = [];
    $qa(`input[data-rfidx="${device.idx}"][data-sensor]:checked`).forEach(function (el) {
      sensors.push(el.dataset.sensor);
    });
    var fanEl = $id('rf_' + device.idx + '_fan');
    var fanEnabled = fanEl && fanEl.checked;
    if (sensors.length > 0 || fanEnabled) {
      var rfEntry = { idx: device.idx, name: device.name, type: device.type };
      if (sensors.length > 0) rfEntry.sensors = sensors;
      if (fanEnabled) rfEntry.fan = true;
      rfSelections.push(rfEntry);
    }
  });

  // Collect virtual remote fan selections
  const vrSelections = [];
  vrDevicesData.forEach(device => {
    var fanEl = $id('vr_' + device.idx + '_fan');
    if (fanEl && fanEl.checked) {
      vrSelections.push({ idx: device.idx, name: device.name, type: device.type, fan: true });
    }
  });

  var compactJson = {
    sscnt: current_status_count,
    d: document.getElementById("hadevicename").value.trim(),
    c: components,
    rf: rfSelections,
    vr: vrSelections
  };
  if (debug) console.log(JSON.stringify(compactJson));
  return compactJson;
}

//
// Setup Wizard
//
var wizardActive = false;
var wizardCurrentStep = 1;
var wizardHasRF = false;
var wizardDeviceCategory = 'other';
var wizardDevType = '';
var wizardIsOptimaInside = false;
var wizardRfStandalone = false;
var wizardSimDevType = null;
var wizardRemotesInterval = null;
var wizardWifistatInterval = null;
var wizardMqttInterval = null;
var wizardRfCo2Device = false;
var wizardHru250_300 = false;

function initWizard(startStep) {
  wizardActive = true;
  $id('menu').style.display = 'none';
  $id('menuLink').style.display = 'none';
  wizardCurrentStep = startStep || 1;
  // Save initial state so wizard persists across reboots
  websock_send('{"wizardsave":' + wizardCurrentStep + '}');
  wizardGoTo(wizardCurrentStep);
}

function wizardGetVisibleSteps() {
  var steps = [1, 2];
  if (wizardHasRF) steps.push(3);
  steps.push(4);
  var haEl = $q('input[name="option-mqtt_ha_active"]:checked');
  if (haEl && haEl.value == '1') steps.push(5);
  return steps;
}

function wizardUpdateIndicators() {
  var visible = wizardGetVisibleSteps();
  $qa('#wizard-indicators li').forEach(function (li) {
    var step = parseInt(li.getAttribute('data-step'));
    if (visible.indexOf(step) === -1) {
      li.style.display = 'none';
    } else {
      li.style.display = '';
      li.classList.remove('active', 'done');
      if (step === wizardCurrentStep) li.classList.add('active');
      else if (step < wizardCurrentStep) li.classList.add('done');
    }
  });
  // Show/hide nav buttons
  var idx = visible.indexOf(wizardCurrentStep);
  var backEl = $id('wizard-back');
  if (backEl) backEl.style.display = (idx > 0) ? '' : 'none';
  var isLast = (idx === visible.length - 1);
  var nextEl = $id('wizard-next');
  if (nextEl) nextEl.style.display = isLast ? 'none' : '';
  var finishEl = $id('wizard-finish');
  if (finishEl) finishEl.style.display = isLast ? '' : 'none';
}

function wizardSaveWifiSettings() {
  var wifi_passwd = $val('passwd');
  var wifi_appasswd = $val('appasswd');
  var secure_credentials = {};
  var enc_passwd = secureCredentials.getEncryptedField(wifi_passwd);
  var enc_appasswd = secureCredentials.getEncryptedField(wifi_appasswd);
  if (enc_passwd) secure_credentials.passwd = enc_passwd;
  if (enc_appasswd) secure_credentials.appasswd = enc_appasswd;

  var dhcpEl = $q('input[name="option-dhcp"]:checked');
  var wifiMsg = {
    wifisettings: {
      ssid: $val('ssid'),
      passwd: enc_passwd ? '********' : wifi_passwd,
      appasswd: enc_appasswd ? '********' : wifi_appasswd,
      dhcp: dhcpEl ? dhcpEl.value : 'on',
      ip: $val('ip'),
      subnet: $val('subnet'),
      gateway: $val('gateway'),
      dns1: $val('dns1'),
      dns2: $val('dns2'),
      hostname: $val('hostname'),
      ntpserver: $val('ntpserver'),
      timezone: $val('timezone'),
      aptimeout: $val('aptimeout')
    }
  };
  if (Object.keys(secure_credentials).length > 0) {
    wifiMsg.wifisettings.secure_credentials = secure_credentials;
  }
  websock_send(JSON.stringify(wifiMsg));
}

function wizardSaveMqttSettings() {
  var mqtt_passwd = $val('mqtt_password');
  var mqtt_secure_credentials = {};
  var enc_mqtt = secureCredentials.getEncryptedField(mqtt_passwd);
  if (enc_mqtt) mqtt_secure_credentials.mqtt_password = enc_mqtt;

  var mqttMsg = {
    systemsettings: {
      mqtt_active: '1',
      mqtt_serverName: $val('mqtt_serverName'),
      mqtt_username: $val('mqtt_username'),
      mqtt_password: enc_mqtt ? '********' : mqtt_passwd,
      mqtt_port: $val('mqtt_port'),
      mqtt_base_topic: $val('mqtt_base_topic')
    }
  };
  if (Object.keys(mqtt_secure_credentials).length > 0) {
    mqttMsg.systemsettings.secure_credentials = mqtt_secure_credentials;
  }
  websock_send(JSON.stringify(mqttMsg));
}

function wizardGoTo(step) {
  // Save WiFi settings when leaving step 1 (so they persist across reboots)
  if (wizardCurrentStep === 1 && step > 1) {
    wizardSaveWifiSettings();
  }
  // Clean up wifistat polling if leaving step 1
  if (wizardCurrentStep === 1) {
    if (wizardWifistatInterval) { clearInterval(wizardWifistatInterval); wizardWifistatInterval = null; }
  }
  // Clean up remotes interval if leaving step 3
  if (wizardCurrentStep === 3 && wizardRemotesInterval) {
    clearInterval(wizardRemotesInterval);
    wizardRemotesInterval = null;
  }
  // Clean up MQTT polling if leaving step 4
  if (wizardCurrentStep === 4 && wizardMqttInterval) {
    clearInterval(wizardMqttInterval);
    wizardMqttInterval = null;
  }
  wizardCurrentStep = step;
  // Persist wizard step across reboots
  websock_send('{"wizardsave":' + step + '}');
  $qa('.wizard-step').forEach(function (el) { el.classList.remove('active'); });
  var stepEl = $id('wizard-step-' + step);
  if (stepEl) stepEl.classList.add('active');
  wizardUpdateIndicators();
  // Load data for step
  if (step === 1) {
    getSettings('wifisetup');
    getSettings('wifistat');
    wizardWifistatInterval = setInterval(function () {
      getSettings('wifistat');
    }, 2000);
  } else if (step === 2) {
    getSettings('ithosetup');
    getSettings('syssetup');
  } else if (step === 3) {
    getSettings('rfsetup');
    getSettings('ithoremotes');
    wizardRemotesInterval = setInterval(function () {
      getSettings('rfsetup');
      getSettings('ithoremotes');
    }, 5000);
    if (wizardActive) {
      var nr = $id('wiz-numrfrem-row'); if (nr) nr.style.display = 'none';
      var rt = $id('wiz-rfremtype-row'); if (rt) rt.style.display = 'none';
      var rb = $id('wiz-rf-buttons'); if (rb) rb.style.display = 'none';
      var rl = $id('wiz-rf-later'); if (rl) rl.style.display = '';
    }
    // Set RF remote type dropdown for standalone mode
    if (wizardRfStandalone) {
      var rfRemTypeEl = $id('wiz-rfremtype');
      if (rfRemTypeEl) rfRemTypeEl.value = '0x1298';
    }
  } else if (step === 4) {
    getSettings('mqttsetup');
  }
}

function wizardNext() {
  var visible = wizardGetVisibleSteps();
  var idx = visible.indexOf(wizardCurrentStep);
  if (idx < visible.length - 1) {
    wizardGoTo(visible[idx + 1]);
  }
}

function wizardBack() {
  var visible = wizardGetVisibleSteps();
  var idx = visible.indexOf(wizardCurrentStep);
  if (idx > 0) {
    wizardGoTo(visible[idx - 1]);
  }
}

function wizardAbort() {
  if (!confirm('Are you sure you want to abort the wizard? No settings will be saved.')) return;
  // Clean up any active intervals
  if (wizardWifistatInterval) { clearInterval(wizardWifistatInterval); wizardWifistatInterval = null; }
  if (wizardRemotesInterval) { clearInterval(wizardRemotesInterval); wizardRemotesInterval = null; }
  if (wizardMqttInterval) { clearInterval(wizardMqttInterval); wizardMqttInterval = null; }
  // Clear wizard state on device
  websock_send('{"wizardclear":true}');
  wizardActive = false;
  // Restore menu and navigate to index
  $id('menu').style.display = '';
  $id('menuLink').style.display = '';
  update_page('index');
}

function wizardDetectDeviceCategory(devtype) {
  if (!devtype || devtype === 'Unkown device type' || devtype === 'Generic Itho device') return 'other';
  if (devtype === 'Heatpump') return 'wpu';
  if (devtype === 'AWHeatpump') return 'awhp';
  if (devtype === 'HRU 250-300') return 'hru250_300';
  if (devtype === 'HRU 350') return 'hru350';
  if (devtype === 'HRU ECO-fan') return 'hru_eco';
  if (devtype === 'CVE-SilentExtPlus') return 'hru200';
  if (devtype.indexOf('CVE') !== -1) return 'cve';
  if (devtype === 'DemandFlow' || devtype === 'QualityFlow') return 'demandflow';
  return 'other';
}

function applyDeviceDefaults() {
  var cat = wizardDeviceCategory;
  // Helper to check a radio by name+value
  function checkRadio(name, value) {
    var el = $q('input[name="' + name + '"][value="' + value + '"]');
    if (el) el.checked = true;
  }

  // PWM2I2C: on for all CVE devices (CVE, CVE ECO2, CVE-Silent, CVE-SilentExtPlus), except Optima Inside
  var isCveDevice = (cat === 'cve' || cat === 'hru200');
  var enablePwm2i2c = isCveDevice && !(wizardDevType === 'CVE-Silent' && wizardIsOptimaInside);
  checkRadio('option-itho_pwm2i2c', enablePwm2i2c ? '1' : '0');
  // Lock PWM2I2C when Optima Inside (must stay off)
  var pwm1 = $id('option-pwm2i2c-1');
  var pwm0 = $id('option-pwm2i2c-0');
  var optimaLock = (wizardDevType === 'CVE-Silent' && wizardIsOptimaInside);
  if (pwm1) pwm1.disabled = optimaLock;
  if (pwm0) pwm0.disabled = optimaLock;

  // 31DA and 31D9: on for most, off for WPU
  var enable31 = (cat === 'cve' || cat === 'hru200' || cat === 'hru_eco' || cat === 'hru350' || cat === 'hru250_300');
  checkRadio('option-itho_31da', enable31 ? '1' : '0');
  checkRadio('option-itho_31d9', enable31 ? '1' : '0');

  // WPU counters (4210): on for WPU, off for others (always visible in wizard); the labels are WPU only, so not for awhp
  checkRadio('option-itho_4210', cat === 'wpu' ? '1' : '0');

  // Virtual remote and related settings
  var useVirtual = (cat !== 'hru250_300' && cat !== 'wpu' && cat !== 'awhp');
  var numvremEl = $id('itho_numvrem');
  if (cat === 'demandflow') {
    if (numvremEl) numvremEl.value = 12;
    checkRadio('option-itho_sendjoin', '0');
    checkRadio('option-itho_forcemedium', '0');
  } else if (useVirtual) {
    if (numvremEl) numvremEl.value = 1;
    checkRadio('option-itho_sendjoin', '1');
    checkRadio('option-itho_forcemedium', '1');
  } else {
    if (numvremEl) numvremEl.value = (cat === 'wpu' || cat === 'awhp' ? 0 : 1);
    checkRadio('option-itho_sendjoin', '0');
    checkRadio('option-itho_forcemedium', '0');
  }

  // Hide virtual remote section for HRU250/300, show RF note instead
  var vremSection = $id('wiz-vrem-section');
  if (vremSection) vremSection.style.display = (cat === 'hru250_300') ? 'none' : '';
  var rfNote = $id('wiz-rf-note');
  if (rfNote) rfNote.style.display = (cat === 'hru250_300') ? '' : 'none';

  // Virtual remote type: RFT AUTO for CVE-Silent, HRU 250-300, HRU 350, and other HRU types
  // Exception: Older CVE devices (DG=0x0, ID=0x4 or 0x14) use RFT CVE
  var vremTypeEl = $id('wiz-vremtype');
  var vremTypeRow = $id('wiz-vremtype-row');
  if (vremTypeRow) vremTypeRow.style.display = useVirtual ? '' : 'none';
  if (vremTypeEl) {
    var devGroup = parseInt(localStorage.getItem("itho_mfr") || "0", 10);
    var devId = parseInt(localStorage.getItem("itho_deviceid") || "0", 10);
    var isOlderCVE = (devGroup === 0x0 && (devId === 0x4 || devId === 0x14));
    if (cat === 'demandflow') {
      vremTypeEl.value = '0x22F8';
    } else {
      var useAuto = !isOlderCVE && (cat === 'cve' || cat === 'hru350' || cat === 'hru_eco' || cat === 'hru200' || cat === 'hru250_300');
      vremTypeEl.value = useAuto ? '0x22F3' : '0x22F1';
    }
  }

  // Update frequency
  var deviceTypeQ = (cat === 'cve' || cat === 'hru200' || cat === 'hru_eco' || cat === 'hru350' || cat === 'hru250_300' || cat === 'demandflow');
  var updatefreqEl = $id('itho_updatefreq');
  if (updatefreqEl) updatefreqEl.value = (deviceTypeQ ? 10 : 60);

  // RF remote type and function defaults:
  // PWM2I2C devices (CVE, HRU200): RFT AUTO, function=receive
  // Non-PWM2I2C HRU devices (HRU350, HRU250-300, HRU ECO): RFT CO2, function=send
  wizardRfCo2Device = (cat === 'hru350' || cat === 'hru250_300' || cat === 'hru_eco');
  wizardHru250_300 = (cat === 'hru250_300');
  var rfRemTypeEl = $id('wiz-rfremtype');
  if (rfRemTypeEl) {
    rfRemTypeEl.value = wizardRfCo2Device ? '0x1298' : '0x22F3';
  }
  // Auto-configure first RF remote as Send+RFTCO2 for non-PWM2I2C HRU devices
  if (wizardRfCo2Device && wizardHasRF) {
    setTimeout(function() { wizardAutoConfigRFRemote(); }, 500);
  }

  // Update device info display
  var hwEl = $id('wiz-hw-revision');
  if (hwEl) hwEl.textContent = (typeof hw_revision !== 'undefined' ? (hw_revision.startsWith('NON-CVE') ? 'Non-CVE' : 'CVE') : 'Unknown');

  // Lock default settings initially
  wizardLockDefaults();
}

function wizardLockDefaults() {
  // List of field IDs to lock
  var fieldsToLock = [
    'option-pwm2i2c-1', 'option-pwm2i2c-0',
    'option-31da-1', 'option-31da-0',
    'option-31d9-1', 'option-31d9-0',
    'option-4210-1', 'option-4210-0',
    'itho_numvrem',
    'option-vremotejoin-1', 'option-vremotejoin-0',
    'option-vremotemedium-1', 'option-vremotemedium-0',
    'wiz-vremtype',
    'itho_updatefreq'
  ];

  fieldsToLock.forEach(function(id) {
    var el = $id(id);
    if (el) {
      el.disabled = true;
      // Don't lock PWM2I2C if it's already locked for Optima Inside
      if ((id === 'option-pwm2i2c-1' || id === 'option-pwm2i2c-0') &&
          wizardDevType === 'CVE-Silent' && wizardIsOptimaInside) {
        // Keep the Optima lock
      }
    }
  });
}

function wizardOverrideDefaults() {
  // Unlock all default fields except Optima-locked PWM2I2C
  var fieldsToUnlock = [
    'option-pwm2i2c-1', 'option-pwm2i2c-0',
    'option-31da-1', 'option-31da-0',
    'option-31d9-1', 'option-31d9-0',
    'option-4210-1', 'option-4210-0',
    'itho_numvrem',
    'option-vremotejoin-1', 'option-vremotejoin-0',
    'option-vremotemedium-1', 'option-vremotemedium-0',
    'wiz-vremtype',
    'itho_updatefreq'
  ];

  fieldsToUnlock.forEach(function(id) {
    var el = $id(id);
    if (el) {
      // Don't unlock PWM2I2C if it's locked for Optima Inside
      var isOptimaLock = ((id === 'option-pwm2i2c-1' || id === 'option-pwm2i2c-0') &&
                          wizardDevType === 'CVE-Silent' && wizardIsOptimaInside);
      if (!isOptimaLock) {
        el.disabled = false;
      }
    }
  });

  // Update button appearance
  var btn = $id('wiz-override-defaults');
  var icon = $id('wiz-override-icon');
  var msg = $id('wiz-override-msg');
  if (btn) {
    btn.disabled = true;
    btn.classList.add('pure-button-disabled');
    btn.innerHTML = '<span id="wiz-override-icon">🔓</span> Defaults Unlocked';
  }
  if (msg) msg.style.display = '';
}

function wizardOnDevInfo(devtype, devgroup, devid) {
  var effectiveType = wizardSimDevType || devtype;
  wizardDeviceCategory = wizardDetectDeviceCategory(effectiveType);
  wizardDevType = effectiveType || '';

  // Store device group and ID if provided
  if (devgroup !== undefined) localStorage.setItem("itho_mfr", devgroup);
  if (devid !== undefined) localStorage.setItem("itho_deviceid", devid);

  var el = $id('wiz-dev-type');
  if (el) el.textContent = (effectiveType || 'Unknown') + (wizardSimDevType ? ' (simulated)' : '');
  // Show CO2 choice for CVE-Silent (device ID 0x1B)
  var co2box = $id('wiz-co2-box');
  if (co2box) co2box.style.display = (effectiveType === 'CVE-Silent') ? '' : 'none';

  // Show RF standalone box when no I2C device detected and RF is available
  var rfStandaloneBox = $id('wiz-rf-standalone-box');
  if (rfStandaloneBox) {
    var noI2C = (wizardDeviceCategory === 'other' && !wizardSimDevType);
    rfStandaloneBox.style.display = (noI2C && wizardHasRF) ? '' : 'none';
  }

  // Force RF available when simulating
  if (wizardSimDevType) {
    wizardHasRF = true;
    wizardUpdateIndicators();
  }
  applyDeviceDefaults();
  // Request status to check for CO2 sensor (may not be available on first boot)
  if (effectiveType === 'CVE-Silent') getSettings('ithostatus');
}

function wizardSetRfStandalone(enabled) {
  wizardRfStandalone = enabled;
  var box = $id('wiz-rf-standalone-box');
  var i2cSection = $id('wiz-i2c-section');
  var vremSection = $id('wiz-vrem-section');
  var rfNote = $id('wiz-rf-note');
  var msg = $id('wiz-rf-standalone-msg');

  if (enabled) {
    // Hide I2C and virtual remote sections
    if (i2cSection) i2cSection.style.display = 'none';
    if (vremSection) vremSection.style.display = 'none';
    if (rfNote) rfNote.style.display = 'none';
    if (msg) { msg.style.display = ''; msg.textContent = 'RF standalone mode enabled. I2C functions and virtual remotes are disabled. Configure an RF remote in the next step.'; }
    // Set RF-only defaults
    function checkRadio(name, value) {
      var el = $q('input[name="' + name + '"][value="' + value + '"]');
      if (el) el.checked = true;
    }
    checkRadio('option-itho_pwm2i2c', '0');
    checkRadio('option-itho_31da', '0');
    checkRadio('option-itho_31d9', '0');
    checkRadio('option-itho_4210', '0');
    checkRadio('option-itho_sendjoin', '0');
    checkRadio('option-itho_forcemedium', '0');
    var numvremEl = $id('itho_numvrem');
    if (numvremEl) numvremEl.value = 0;
    // Auto-configure RF remote as Send+RFTCO2
    wizardRfCo2Device = true;
    var rfRemTypeEl = $id('wiz-rfremtype');
    if (rfRemTypeEl) rfRemTypeEl.value = '0x1298'; // RFT CO2
    if (wizardHasRF) setTimeout(function() { wizardAutoConfigRFRemote(); }, 500);
    // Show join section on step 3
    var joinSection = $id('wiz-join-section');
    if (joinSection) joinSection.style.display = '';
  } else {
    if (i2cSection) i2cSection.style.display = '';
    if (msg) msg.style.display = 'none';
    var joinSection = $id('wiz-join-section');
    if (joinSection) joinSection.style.display = 'none';
    applyDeviceDefaults();
  }
}

var wizardJoinPollInterval = null;

function wizardJoin() {
  var btn = $id('wiz-join-btn');
  var status = $id('wiz-join-status');
  var successBox = $id('wiz-join-success');
  var failBox = $id('wiz-join-fail');
  if (btn) btn.disabled = true;
  if (successBox) successBox.style.display = 'none';
  if (failBox) failBox.style.display = 'none';

  // Check if remote 0 is configured
  var idEl = $id('id_remote-0');
  var funcEl = $id('func_remote-0');
  if (!idEl || !idEl.value || idEl.value === 'empty slot' || idEl.value === '0,0,0') {
    if (status) status.textContent = 'Error: configure an RF remote first (click Update)';
    if (btn) btn.disabled = false;
    return;
  }
  if (funcEl && parseInt(funcEl.value) !== 5) {
    if (status) status.textContent = 'Error: remote must be set to Send function';
    if (btn) btn.disabled = false;
    return;
  }

  if (status) status.textContent = 'Saving remote configuration...';

  // Save remote config — force RFT CO2 type in standalone mode
  var rfRemType = wizardRfStandalone ? 0x1298 : (function() {
    var typeEl = $id('type_remote-0');
    return typeEl ? parseInt(typeEl.value) : 0x1298;
  })();
  var remfuncVal = funcEl ? parseInt(funcEl.value) : 5;
  var nameEl = $id('name_remote-0');
  var nameVal = nameEl ? nameEl.value : 'rftco2';
  // Parse the ID from the text field (format: "AB,21,9F")
  var idArr = [0, 0, 0];
  if (idEl && idEl.value && idEl.value !== 'empty slot') {
    var parts = idEl.value.split(',');
    if (parts.length >= 3) {
      idArr = [parseInt(parts[0], 16), parseInt(parts[1], 16), parseInt(parts[2], 16)];
    }
  }
  websock_send(JSON.stringify({
    itho_update_remote: 0,
    remtype: rfRemType,
    remfunc: remfuncVal,
    value: nameVal,
    id: idArr
  }));

  // Wait for save to be processed, then send join
  setTimeout(function() {
    if (status) status.textContent = 'Join command sent. Waiting for device to accept...';
    websock_send(JSON.stringify({remote: 0, command: 'join'}));

    // Poll for result
    var pollCount = 0;
    wizardJoinPollInterval = setInterval(function() {
      pollCount++;
      websock_send(JSON.stringify({get_bind_result: true}));
      if (pollCount > 20) { // 10 seconds
        clearInterval(wizardJoinPollInterval);
        if (btn) btn.disabled = false;
        if (status) status.textContent = '';
        if (failBox) failBox.style.display = '';
      }
    }, 500);
  }, 2000);
}

function wizardOnBindResult(result) {
  if (wizardJoinPollInterval) clearInterval(wizardJoinPollInterval);
  var btn = $id('wiz-join-btn');
  var status = $id('wiz-join-status');
  var successBox = $id('wiz-join-success');
  var failBox = $id('wiz-join-fail');

  if (result === 1) {
    if (status) status.textContent = '';
    if (successBox) successBox.style.display = '';
    if (failBox) failBox.style.display = 'none';
    if (btn) btn.disabled = false;
  } else if (result === -1) {
    if (status) status.textContent = '';
    if (successBox) successBox.style.display = 'none';
    if (failBox) failBox.style.display = '';
    if (btn) btn.disabled = false;
  }
}

function wizardSetCO2Choice(isOptima) {
  wizardIsOptimaInside = isOptima;
  applyDeviceDefaults();
  var msg = $id('wiz-co2-chosen');
  if (msg) {
    msg.style.display = '';
    msg.textContent = isOptima
      ? 'Configured for Optima Inside: PWM2I2C disabled, virtual remote enabled.'
      : 'Configured for standard CVE (no built-in CO2): PWM2I2C enabled.';
  }
}

function wizardAutoConfigRFRemote() {
  var idEl = $id('id_remote-0');
  var rfIdEl = $id('module_rf_id_str');
  if (!idEl || !rfIdEl) return;
  // Only auto-fill if the slot is empty
  if (idEl.value === 'empty slot' || idEl.value === '0,0,0' || idEl.value === '') {
    idEl.value = rfIdEl.value;
  }
  // Set remote function to Send (5)
  var funcEl = $id('func_remote-0');
  if (funcEl) {
    funcEl.value = '5';
    funcEl.disabled = false;
  }
  // Set type to RFT CO2 in standalone mode
  var typeEl = $id('type_remote-0');
  if (typeEl && wizardRfStandalone) {
    typeEl.value = 0x1298; // RFT CO2
  }
  // Set name
  var nameEl = $id('name_remote-0');
  if (nameEl && (!nameEl.value || nameEl.value === '' || nameEl.value === 'RF Send')) {
    nameEl.value = wizardRfStandalone ? 'rftco2' : 'RF Send';
    nameEl.readOnly = false;
  }
}

function wizardFinish() {
  // Helper to get checked radio value
  function checkedVal(name) {
    var el = $q('input[name="' + name + '"]:checked');
    return el ? el.value : undefined;
  }

  // 1. Save WiFi settings (also saved when leaving step 1, but save again with latest values)
  wizardSaveWifiSettings();

  // 2. Save system settings (device defaults from step 2)
  var sendjoinVal = parseInt(checkedVal('option-itho_sendjoin') || '0');
  var forcemediumVal = parseInt(checkedVal('option-itho_forcemedium') || '0');
  var sysMsg = {
    systemsettings: {
      itho_pwm2i2c: parseInt(checkedVal('option-itho_pwm2i2c') || '0'),
      itho_31da: parseInt(checkedVal('option-itho_31da') || '0'),
      itho_31d9: parseInt(checkedVal('option-itho_31d9') || '0'),
      itho_numvrem: parseInt($val('itho_numvrem') || '0'),
      itho_sendjoin: sendjoinVal,
      itho_forcemedium: forcemediumVal,
      itho_updatefreq: parseInt($val('itho_updatefreq') || '5'),
      itho_4210: parseInt(checkedVal('option-itho_4210') || '0')
    }
  };
  // For non-PWM2I2C HRU devices: enable RF CO2 join on next boot
  // Skip if standalone — join already happened in the wizard
  if (wizardRfCo2Device && !wizardRfStandalone) {
    sysMsg.systemsettings.itho_rf_co2_join = 1;
  }
  // RF standalone mode
  if (wizardRfStandalone) {
    sysMsg.systemsettings.itho_rf_standalone = 1;
    sysMsg.systemsettings.itho_control_interface = 1;
  }
  websock_send(JSON.stringify(sysMsg));

  // 2b. Save virtual remote type (if virtual remote is configured)
  var vremTypeEl = $id('wiz-vremtype');
  if (vremTypeEl && parseInt($val('itho_numvrem')) > 0) {
    var vremType = parseInt(vremTypeEl.value);
    websock_send(JSON.stringify({itho_update_vremote: 0, remtype: vremType, value: 'remote0'}));
  }

  // 2c. Save RF remote type for all configured RF remotes
  var rfRemTypeEl = $id('wiz-rfremtype');
  if (rfRemTypeEl) {
    var rfRemType = parseInt(rfRemTypeEl.value);
    var rfSaved = false;
    // Try saving from remotes table DOM (when remotes were loaded)
    if (remotesCount > 0) {
      for (var ri = 0; ri < remotesCount; ri++) {
        var idEl = $id('id_remote-' + ri);
        if (idEl && idEl.value && idEl.value !== 'empty slot') {
          var funcEl = $id('func_remote-' + ri);
          var remfuncVal = funcEl ? parseInt(funcEl.value) : 1;
          var typeEl = $id('type_remote-' + ri);
          var remTypeVal = typeEl ? parseInt(typeEl.value) : rfRemType;
          var remMsg = {
            itho_update_remote: ri,
            remtype: remTypeVal,
            remfunc: remfuncVal,
            value: $id('name_remote-' + ri) ? $id('name_remote-' + ri).value : '',
            id: idEl.value.split(',').map(function(s) { return parseInt(s, 16); })
          };
          websock_send(JSON.stringify(remMsg));
          rfSaved = true;
        }
      }
    }
    // Fallback: if no remotes in table but wizard auto-configured a Send remote, save directly
    if (!rfSaved && wizardRfCo2Device && wizardHasRF) {
      var rfIdEl = $id('module_rf_id_str');
      if (rfIdEl && rfIdEl.value) {
        var idParts = rfIdEl.value.match(/.{1,2}/g);
        if (idParts && idParts.length >= 3) {
          websock_send(JSON.stringify({
            itho_update_remote: 0,
            remtype: rfRemType,
            remfunc: 5,
            value: 'RF Send',
            id: idParts.slice(0, 3).map(function(s) { return parseInt(s, 16); })
          }));
        }
      }
    }
  }

  // 3. Save MQTT settings
  var mqtt_passwd = $val('mqtt_password');
  var mqtt_secure_credentials = {};
  var enc_mqtt = secureCredentials.getEncryptedField(mqtt_passwd);
  if (enc_mqtt) mqtt_secure_credentials.mqtt_password = enc_mqtt;

  var mqttMsg = {
    systemsettings: {
      mqtt_active: checkedVal('option-mqtt_active'),
      mqtt_serverName: $val('mqtt_serverName'),
      mqtt_username: $val('mqtt_username'),
      mqtt_password: enc_mqtt ? '********' : mqtt_passwd,
      mqtt_port: $val('mqtt_port'),
      mqtt_base_topic: $val('mqtt_base_topic'),
      mqtt_ha_active: checkedVal('option-mqtt_ha_active')
    }
  };
  if (Object.keys(mqtt_secure_credentials).length > 0) {
    mqttMsg.systemsettings.secure_credentials = mqtt_secure_credentials;
  }
  websock_send(JSON.stringify(mqttMsg));

  // 4. Clear wizard state
  websock_send('{"wizardclear":true}');

  // Determine what action is needed
  var ssidChanged = $val('ssid') !== '';
  var joinEnabled = sendjoinVal !== '0';
  var rfCo2JoinEnabled = wizardRfCo2Device;
  var needsPowerCycle = !wizardRfStandalone && ((joinEnabled && forcemediumVal !== '0') || (rfCo2JoinEnabled && !wizardHru250_300));
  var needsReboot = wizardRfStandalone || (ssidChanged && !needsPowerCycle);

  // Build target URL — prefer IP address, fall back to hostname.local
  var ipSpan = $q('[name="wifiip"]');
  var ipAddr = ipSpan ? ipSpan.textContent : '';
  var hasIp = (ipAddr && ipAddr !== 'unknown' && ipAddr !== '0.0.0.0');
  var dhcpEl = $q('input[name="option-dhcp"]:checked');
  var dhcp = dhcpEl ? dhcpEl.value : 'on';
  var hostnameUrl;
  if (dhcp === 'off') {
    hostnameUrl = 'http://' + ($val('ip') || '192.168.4.1');
  } else {
    hostnameUrl = 'http://' + ($val('hostname') || 'nrg-itho') + '.local';
  }
  var targetUrl = hasIp ? ('http://' + ipAddr) : hostnameUrl;

  var urlMsg = 'Device will be available at: <a href="' + targetUrl + '">' + targetUrl + '</a>';
  if (hasIp && hostnameUrl !== targetUrl) {
    urlMsg += '<br>or: <a href="' + hostnameUrl + '">' + hostnameUrl + '</a>';
  }

  // Show overlay
  $id('wizard-reboot-overlay').style.display = '';
  $id('wizard-reboot-url').innerHTML = urlMsg;

  if (needsPowerCycle) {
    // Don't reboot — instruct user to power cycle the Itho unit instead
    var pcMsg = $id('wizard-powercycle-msg');
    if (pcMsg) {
      pcMsg.style.display = '';
      if (rfCo2JoinEnabled && !wizardHru250_300) {
        pcMsg.innerHTML = '<strong>Important:</strong> Power cycle your Itho unit. The add-on will automatically send an RF CO2 join command within 2 minutes after boot. After successful pairing, the add-on will control your Itho via RF CO2 demand commands.';
      } else {
        pcMsg.innerHTML = '<strong>Important:</strong> Power cycle your Itho unit to complete the virtual remote pairing. The add-on will restart together with the unit.';
      }
    }
    if (ssidChanged) {
      var wifiMsg = $id('wizard-wifi-reconnect');
      if (wifiMsg) wifiMsg.style.display = '';
    }
    $id('wizard-finish-status').innerHTML = 'Settings saved. <a href="' + targetUrl + '">Go to device</a>';
  } else if (wizardHru250_300 && rfCo2JoinEnabled) {
    // HRU250-300: user must manually put Itho in learn mode, then send join
    var pcMsg = $id('wizard-powercycle-msg');
    if (pcMsg) {
      pcMsg.style.display = '';
      pcMsg.innerHTML = '<strong>HRU 250/300:</strong> Put your Itho in learn mode (refer to your Itho manual).<br>' +
        'Then click the button below to send the RF CO2 join command.<br><br>' +
        '<button id="wizard-send-rf-join" type="button" class="pure-button pure-button-primary">Send RF CO2 Join</button>' +
        '<span id="wizard-join-status" style="margin-left:10px"></span>';
    }
    $id('wizard-finish-status').innerHTML = 'Settings saved. Waiting for RF CO2 join...';
    // Attach handler for the join button
    setTimeout(function() {
      var joinBtn = $id('wizard-send-rf-join');
      if (joinBtn) {
        joinBtn.addEventListener('click', function() {
          websock_send('{"rfremotecmd":"join","rfremoteindex":0}');
          var st = $id('wizard-join-status');
          if (st) st.textContent = 'Join command sent, waiting for response...';
        });
      }
    }, 100);
  } else if (needsReboot) {
    $id('wizard-finish-status').textContent = 'Saving configuration and rebooting...';
    $id('wizard-reboot-msg').style.display = '';
    var wifiMsg = $id('wizard-wifi-reconnect');
    if (wifiMsg) wifiMsg.style.display = '';
    setTimeout(function () {
      websock_send('{"reboot":true}');
    }, 1000);

    var countdown = 30;
    var cdInterval = setInterval(function () {
      countdown--;
      $id('wizard-reboot-countdown').textContent = countdown;
      if (countdown <= 0) {
        clearInterval(cdInterval);
        window.location.href = targetUrl;
      }
    }, 1000);
  } else {
    $id('wizard-finish-status').innerHTML = 'Settings saved successfully. <a href="' + targetUrl + '">Go to device</a>';
  }
}

//
// HTML string literals
//
