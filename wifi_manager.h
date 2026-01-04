#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include "config.h"
#include "storage.h"

// =============================================================================
// WiFi Manager - Handles connection and AP mode setup
// =============================================================================

class WiFiManager {
private:
    WebServer* server = nullptr;
    DNSServer* dnsServer = nullptr;
    bool ap_mode = false;
    bool connected = false;
    String local_ip = "";

    // Captive portal HTML
    const char* portal_html = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <title>SmartRadio Setup</title>
    <style>
        body { font-family: Arial; margin: 20px; background: #1a1a1a; color: #fff; }
        .container { max-width: 400px; margin: auto; }
        h1 { color: #4CAF50; }
        input, textarea { width: 100%; padding: 10px; margin: 8px 0; 
                         box-sizing: border-box; background: #333; color: #fff; 
                         border: 1px solid #555; border-radius: 4px; }
        button { background: #4CAF50; color: white; padding: 12px 20px; 
                border: none; cursor: pointer; width: 100%; margin: 8px 0; 
                border-radius: 4px; }
        button:hover { background: #45a049; }
        .section { margin: 20px 0; padding: 15px; background: #2a2a2a; 
                  border-radius: 8px; }
    </style>
</head>
<body>
    <div class='container'>
        <h1>🎵 SmartRadio Setup</h1>
        
        <div class='section'>
            <h2>WiFi Settings</h2>
            <form action='/save_wifi' method='POST'>
                <label>SSID:</label>
                <input type='text' name='ssid' required>
                <label>Password:</label>
                <input type='password' name='pass'>
                <button type='submit'>Save WiFi</button>
            </form>
        </div>
        
        <div class='section'>
            <h2>AI Settings</h2>
            <form action='/save_ai' method='POST'>
                <label>OpenAI API Key:</label>
                <input type='password' name='openai' placeholder='sk-...'>
                <label>Claude API Key:</label>
                <input type='password' name='claude' placeholder='sk-ant-...'>
                <button type='submit'>Save AI Keys</button>
            </form>
        </div>
        
        <p style='text-align: center; color: #888; margin-top: 30px;'>
            After saving, device will restart
        </p>
    </div>
</body>
</html>
)rawliteral";

    const char* success_html = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <title>Success</title>
    <style>
        body { font-family: Arial; background: #1A1A2E; color: #fff; padding: 40px; text-align: center; }
        h1 { color: #00E676; }
    </style>
</head>
<body>
    <h1>Settings Saved!</h1>
    <p>Device will restart and connect to your WiFi.</p>
    <p>You can close this page.</p>
</body>
</html>
)rawliteral";

public:
    // -------------------------------------------------------------------------
    // Connection Methods
    // -------------------------------------------------------------------------

    bool connect() {
        String ssid = storage.getWiFiSSID();
        String pass = storage.getWiFiPassword();

        if (ssid.length() == 0) {
            return false;
        }

        WiFi.mode(WIFI_STA);
        WiFi.begin(ssid.c_str(), pass.c_str());

        unsigned long start = millis();
        while (WiFi.status() != WL_CONNECTED) {
            if (millis() - start > WIFI_CONNECT_TIMEOUT) {
                connected = false;
                return false;
            }
            delay(100);
        }

        connected = true;
        local_ip = WiFi.localIP().toString();
        
        // Start webserver also in normal WiFi mode
        startWebServer();
        Serial.printf("[WiFi] Setup page available at: http://%s\n", local_ip.c_str());
        
        return true;
    }

    bool isConnected() {
        // Only connected if in station mode AND actually connected
        if (ap_mode) {
            connected = false;
        } else {
            connected = (WiFi.status() == WL_CONNECTED);
        }
        return connected;
    }

    String getIP() {
        return local_ip;
    }

    // -------------------------------------------------------------------------
    // AP Mode (Captive Portal)
    // -------------------------------------------------------------------------
    
    void startWebServer() {
        // Always recreate server
        if (server) {
            server->stop();
            delete server;
        }
        
        server = new WebServer(80);
        server->on("/", [this]() { handleRoot(); });
        server->on("/setup", [this]() { handleRoot(); });
        server->on("/save_wifi", HTTP_POST, [this]() { handleSaveWiFi(); });
        server->on("/save_ai", HTTP_POST, [this]() { handleSaveAI(); });
        server->onNotFound([this]() { handleRoot(); });  // Captive portal redirect
        server->begin();
        
        Serial.println("[WiFi] WebServer started on port 80");
    }

    void startAPMode() {
        Serial.println("[WiFi] Starting AP mode...");
        disconnect();
        
        // Configure AP IP address
        IPAddress local_IP(192, 168, 4, 1);
        IPAddress gateway(192, 168, 4, 1);
        IPAddress subnet(255, 255, 255, 0);
        
        WiFi.mode(WIFI_AP);
        WiFi.softAPConfig(local_IP, gateway, subnet);
        WiFi.softAP(WIFI_AP_SSID, WIFI_AP_PASS);
        
        Serial.printf("[WiFi] AP IP: %s\n", WiFi.softAPIP().toString().c_str());
        
        // Start DNS server for captive portal
        if (!dnsServer) {
            dnsServer = new DNSServer();
            dnsServer->start(53, "*", local_IP);
            Serial.println("[WiFi] DNS Server started");
        }
        
        // Start web server
        startWebServer();
        
        ap_mode = true;
        Serial.printf("[WiFi] AP started: %s\n", WIFI_AP_SSID);
        Serial.println("[WiFi] Setup: http://192.168.4.1");
    }

    void stopAPMode() {
        if (!ap_mode) return;
        
        Serial.println("[WiFi] Stopping AP mode...");
        
        // Stop DNS server
        if (dnsServer) {
            dnsServer->stop();
            delete dnsServer;
            dnsServer = nullptr;
        }
        
        // Stop web server
        if (server) {
            server->stop();
            delete server;
            server = nullptr;
        }
        
        // Stop AP
        WiFi.softAPdisconnect(true);
        WiFi.mode(WIFI_STA);
        
        ap_mode = false;
        
        // Try to reconnect to saved WiFi
        if (storage.hasWiFiCredentials()) {
            Serial.println("[WiFi] Reconnecting to saved network...");
            
            // Give hardware time to switch modes
            delay(500);
            
            // Force reconnect
            connected = false;
            connect();
        }
        
        Serial.println("[WiFi] AP mode stopped");
    }

    bool isAPMode() { return ap_mode; }

    // -------------------------------------------------------------------------
    // Loop Handler (call in main loop when in AP mode)
    // -------------------------------------------------------------------------

    void handle() {
        if (server) {
            server->handleClient();
        }
        if (ap_mode) {
            if (dnsServer) dnsServer->processNextRequest();
        }
    }

    // -------------------------------------------------------------------------
    // Disconnect
    // -------------------------------------------------------------------------

    void disconnect() {
        WiFi.disconnect();
        connected = false;
        local_ip = "";
    }

    void handleRoot() {
        // Load saved values
        String saved_ssid = storage.getWiFiSSID();
        String saved_openai = storage.getOpenAIKey();
        String saved_claude = storage.getClaudeKey();
        
        // Mask API keys for display (show only first 7 chars)
        String display_openai = "";
        String display_claude = "";
        if (saved_openai.length() > 0) {
            display_openai = saved_openai.substring(0, min(7, (int)saved_openai.length())) + "...";
        }
        if (saved_claude.length() > 0) {
            display_claude = saved_claude.substring(0, min(7, (int)saved_claude.length())) + "...";
        }
        
        String html = R"(
<!DOCTYPE html>
<html>
<head>
    <meta name='viewport' content='width=device-width,initial-scale=1'>
    <title>SmartRadio Setup</title>
    <style>
        body { font-family: Arial; margin: 20px; background: #1a1a1a; color: #fff; }
        .container { max-width: 400px; margin: auto; }
        h1 { color: #4CAF50; }
        .section { margin: 20px 0; padding: 15px; background: #2a2a2a; border-radius: 8px; }
        input { width: 100%; padding: 10px; margin: 8px 0; box-sizing: border-box; 
                background: #333; color: #fff; border: 1px solid #555; border-radius: 4px; }
        button { background: #4CAF50; color: white; padding: 12px; border: none; 
                cursor: pointer; width: 100%; margin: 8px 0; border-radius: 4px; }
        button:hover { background: #45a049; }
        .saved { color: #4CAF50; font-size: 0.9em; margin-top: 5px; }
    </style>
</head>
<body>
    <div class='container'>
        <h1>🎵 SmartRadio Setup</h1>
        <div class='section'>
            <h2>WiFi Settings</h2>
            <form action='/save_wifi' method='POST'>
                <label>SSID:</label>
                <input type='text' name='ssid' value=')" + saved_ssid + R"(' required>
                <label>Password:</label>
                <input type='password' name='pass' placeholder='Leave empty to keep current'>
                <button type='submit'>Save WiFi</button>
            </form>
        </div>
        <div class='section'>
            <h2>AI Settings</h2>
            <form action='/save_ai' method='POST'>
                <label>OpenAI API Key:</label>
                <input type='password' name='openai' placeholder=')" + (display_openai.length() > 0 ? display_openai : "sk-...") + R"('>
                <label>Claude API Key:</label>
                <input type='password' name='claude' placeholder=')" + (display_claude.length() > 0 ? display_claude : "sk-ant-...") + R"('>
                <button type='submit'>Save AI Keys</button>
            </form>
        </div>
        <p style='text-align: center; color: #888; margin-top: 30px;'>
            After saving WiFi, device will restart
        </p>
    </div>
</body>
</html>
        )";
        
        if (server) server->send(200, "text/html", html);
    }

    void handleSaveWiFi() {
        if (!server) return;
        
        String ssid = server->arg("ssid");
        String pass = server->arg("pass");
        
        if (ssid.length() > 0) {
            storage.saveWiFiCredentials(ssid.c_str(), pass.c_str());
            
            String html = "<html><body style='background:#1a1a1a;color:#fff;font-family:Arial;text-align:center;padding:50px'>";
            html += "<h1 style='color:#4CAF50'>✓ WiFi Saved!</h1>";
            html += "<p>Device will restart in 3 seconds...</p></body></html>";
            server->send(200, "text/html", html);
            
            delay(3000);
            ESP.restart();
        } else {
            server->send(400, "text/plain", "SSID required");
        }
    }

    void handleSaveAI() {
        if (!server) return;
        
        String openai = server->arg("openai");
        String claude = server->arg("claude");
        
        if (openai.length() > 0) {
            storage.saveOpenAIKey(openai.c_str());
        }
        if (claude.length() > 0) {
            storage.saveClaudeKey(claude.c_str());
        }
        
        String html = "<html><body style='background:#1a1a1a;color:#fff;font-family:Arial;text-align:center;padding:50px'>";
        html += "<h1 style='color:#4CAF50'>✓ AI Keys Saved!</h1>";
        html += "<p><a href='/' style='color:#4CAF50'>Back to Setup</a></p></body></html>";
        server->send(200, "text/html", html);
    }

};

// Global WiFi manager instance
WiFiManager wifiManager;

#endif // WIFI_MANAGER_H
