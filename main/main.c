#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "esp_http_server.h"

static const char *TAG = "C5_DASH";
#define AP_SSID "C5-WiFi-Dashboard"
#define AP_PASS "C5scan2026"
#define MAX_APS 40

static const char INDEX_HTML[] =
"<!doctype html><html lang='en'><head><meta charset='utf-8'>"
"<meta name='viewport' content='width=device-width,initial-scale=1'>"
"<title>ESP32-C5 Wi-Fi Dashboard</title><style>"
"body{margin:0;background:#101827;color:#e8eef8;font:16px system-ui}"
".wrap{max-width:850px;margin:auto;padding:22px}.card{background:#1b2940;"
"border:1px solid #30435f;border-radius:16px;padding:18px;margin:14px 0}"
"h1{font-size:25px;margin:0 0 6px}.muted{color:#9fb0c9;font-size:13px}"
"button{background:#4f8cff;color:white;border:0;border-radius:10px;padding:12px 18px;"
"font-weight:700;cursor:pointer}button:disabled{opacity:.5}input{background:#101827;"
"color:white;border:1px solid #425675;border-radius:9px;padding:11px;width:90px}"
"table{width:100%;border-collapse:collapse;font-size:14px}td,th{text-align:left;"
"padding:10px 6px;border-bottom:1px solid #30435f}th{color:#9fb0c9}"
".pill{display:inline-block;padding:4px 8px;border-radius:20px;background:#293d5c;"
"font-size:12px}.good{color:#83e1ad}.row{display:flex;gap:12px;align-items:center;"
"flex-wrap:wrap}.wide{overflow-x:auto}a{color:#8ab4ff}"
"</style></head><body><div class='wrap'><div class='card'>"
"<div class='pill good'>ESP32-C5 ONLINE</div><h1>Wi-Fi Dashboard</h1>"
"<div class='muted'>Dual-band scan · 2.4 GHz and 5 GHz · local control panel</div>"
"<p>Connect to <b>C5-WiFi-Dashboard</b> and open <b>http://192.168.4.1</b>.</p>"
"<div class='row'><button id='scan' onclick='scan()'>SCAN NETWORKS</button>"
"<span id='status' class='muted'>Ready</span></div></div>"
"<div class='card'><h2>Found access points</h2><div class='wide'><table>"
"<thead><tr><th>ID</th><th>SSID</th><th>Band</th><th>Channel</th><th>RSSI</th><th>BSSID</th></tr></thead>"
"<tbody id='aps'><tr><td colspan='6' class='muted'>Press SCAN NETWORKS</td></tr></tbody>"
"</table></div></div><div class='card'><h2>Inspect a network</h2>"
"<div class='row'><label for='idx'>Network ID</label><input id='idx' type='number' min='0' value='0'>"
"<button onclick='inspectAp()'>SHOW DETAILS</button></div><p id='details' class='muted'>Choose an ID from the table.</p>"
"</div><div class='muted'>This panel is for Wi-Fi discovery and passive diagnostics. "
"It does not disconnect devices or transmit deauthentication frames.</div></div>"
"<script>let aps=[];async function scan(){let b=document.getElementById('scan'),s=document.getElementById('status');"
"b.disabled=true;s.textContent='Scanning…';try{let r=await fetch('/api/scan');let j=await r.json();"
"if(!r.ok)throw Error(j.error||'Scan failed');aps=j.aps||[];let tb=document.getElementById('aps');"
"tb.innerHTML='';if(!aps.length){tb.innerHTML='<tr><td colspan=\"6\">No networks found</td></tr>';}"
"aps.forEach(a=>{let tr=document.createElement('tr');[a.id,a.ssid||'(hidden)',a.band,a.channel,a.rssi+' dBm',a.bssid]"
".forEach(v=>{let td=document.createElement('td');td.textContent=v;tr.appendChild(td)});tb.appendChild(tr)});"
"s.textContent='Found '+aps.length+' networks';}catch(e){s.textContent='Error: '+e.message;}finally{b.disabled=false;}}"
"function inspectAp(){let n=Number(document.getElementById('idx').value),a=aps.find(x=>x.id===n);"
"document.getElementById('details').textContent=a?`SSID: ${a.ssid||'(hidden)'} · ${a.band} · channel ${a.channel} · ${a.rssi} dBm · BSSID ${a.bssid}`:'No network with that ID. Scan first.';}"
"</script></body></html>";

static esp_err_t root_get(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    return httpd_resp_send(req, INDEX_HTML, HTTPD_RESP_USE_STRLEN);
}

static esp_err_t scan_get(httpd_req_t *req)
{
    wifi_scan_config_t cfg = {
        .ssid = NULL,
        .bssid = NULL,
        .channel = 0,
        .show_hidden = true,
        .scan_type = WIFI_SCAN_TYPE_PASSIVE,
        .scan_time = { .active = { .min = 0, .max = 0 }, .passive = 120 }
    };

    esp_err_t err = esp_wifi_scan_start(&cfg, true);
    if (err != ESP_OK) {
        httpd_resp_set_status(req, "503 Service Unavailable");
        httpd_resp_set_type(req, "application/json");
        char msg[96];
        snprintf(msg, sizeof(msg), "{\"error\":\"Wi-Fi scan failed (%s)\"}", esp_err_to_name(err));
        return httpd_resp_sendstr(req, msg);
    }

    uint16_t count = 0;
    err = esp_wifi_scan_get_ap_num(&count);
    if (err != ESP_OK) count = 0;
    if (count > MAX_APS) count = MAX_APS;

    wifi_ap_record_t records[MAX_APS];
    memset(records, 0, sizeof(records));
    if (count > 0) {
        err = esp_wifi_scan_get_ap_records(&count, records);
        if (err != ESP_OK) count = 0;
    }

    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    httpd_resp_sendstr_chunk(req, "{\"aps\":[");
    for (int i = 0; i < count; i++) {
        char ssid[33];
        memcpy(ssid, records[i].ssid, 32);
        ssid[32] = '\0';
        for (int k = 0; ssid[k]; k++) {
            if (ssid[k] == '"' || ssid[k] == '\\') ssid[k] = '_';
            if ((unsigned char)ssid[k] < 32) ssid[k] = '_';
        }
        char row[256];
        const char *band = records[i].primary <= 14 ? "2.4 GHz" : "5 GHz";
        snprintf(row, sizeof(row),
                 "%s{\"id\":%d,\"ssid\":\"%s\",\"band\":\"%s\",\"channel\":%u,"
                 "\"rssi\":%d,\"bssid\":\"%02X:%02X:%02X:%02X:%02X:%02X\"}",
                 i ? "," : "", i, ssid, band, records[i].primary, records[i].rssi,
                 records[i].bssid[0], records[i].bssid[1], records[i].bssid[2],
                 records[i].bssid[3], records[i].bssid[4], records[i].bssid[5]);
        httpd_resp_sendstr_chunk(req, row);
    }
    httpd_resp_sendstr_chunk(req, "]}");
    return httpd_resp_sendstr_chunk(req, NULL);
}

static void start_webserver(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = 80;
    httpd_handle_t server = NULL;
    if (httpd_start(&server, &config) == ESP_OK) {
        httpd_uri_t root = { .uri = "/", .method = HTTP_GET, .handler = root_get };
        httpd_uri_t scan = { .uri = "/api/scan", .method = HTTP_GET, .handler = scan_get };
        httpd_register_uri_handler(server, &root);
        httpd_register_uri_handler(server, &scan);
        ESP_LOGI(TAG, "Web dashboard started");
    }
}

void app_main(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    esp_netif_create_default_wifi_ap();
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));
    ESP_ERROR_CHECK(esp_wifi_set_band_mode(WIFI_BAND_MODE_AUTO));

    wifi_config_t ap_config = { 0 };
    strcpy((char *)ap_config.ap.ssid, AP_SSID);
    strcpy((char *)ap_config.ap.password, AP_PASS);
    ap_config.ap.ssid_len = strlen(AP_SSID);
    ap_config.ap.channel = 1;
    ap_config.ap.max_connection = 4;
    ap_config.ap.authmode = WIFI_AUTH_WPA2_PSK;
    ap_config.ap.pmf_cfg.capable = true;
    ap_config.ap.pmf_cfg.required = false;

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "Connect to SSID: %s", AP_SSID);
    ESP_LOGI(TAG, "Password: %s", AP_PASS);
    ESP_LOGI(TAG, "Open http://192.168.4.1");
    start_webserver();
}
