ESP32-C5 Wi-Fi Dashboard (ESP-IDF project)
===========================================

Features
- SoftAP web panel at http://192.168.4.1
- Passive Wi-Fi scan and list of visible APs
- Shows SSID, BSSID, channel, band and RSSI
- AP selection by scan ID for viewing details only
- No deauthentication or client-disconnection feature

Access point
- SSID: C5-WiFi-Dashboard
- Password: C5scan2026
- URL: http://192.168.4.1

Build (Windows 11)
1. Install Espressif ESP-IDF v5.5.x with ESP32-C5 support using the official
   ESP-IDF Windows Installer.
2. Open "ESP-IDF 5.5.x PowerShell" from the Start menu.
3. Change directory to this project folder.
4. Run:
     idf.py set-target esp32c5
     idf.py build
5. Connect the board and confirm its port is COM9.
6. Flash:
     idf.py -p COM9 flash monitor

IMPORTANT
- This is source code, not a prebuilt .bin. It must be built with ESP-IDF.
- The ESP32-C5 does not operate on 2.4 GHz and 5 GHz simultaneously.
  The AUTO band mode allows it to use both bands, scanning channels in turn.
- Scanning while SoftAP is running uses AP+STA mode and may temporarily affect
  the dashboard connection depending on the ESP-IDF/driver version.
- If the build reports a missing API/field, use the exact ESP-IDF 5.5.x release
  and share the first compiler error.
- The provided flash layout is for a 4 MB flash device. Verify actual flash
  size before flashing.
