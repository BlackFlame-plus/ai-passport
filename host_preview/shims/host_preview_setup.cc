/* Host-preview init: seed a mock AP so phone_setup's Wi-Fi step can succeed. */

#include "ssid_manager.h"
#include "wifi_manager.h"

namespace {

void host_preview_seed_networks(void)
{
    /* First-run path: no saved credentials; page requires connect. */
    SsidManager::GetInstance().Clear();
    WifiManager::GetInstance().HostClearScanResults();
    WifiManager::GetInstance().HostSeedScanResult("Preview-WiFi", -50, WIFI_AUTH_WPA2_PSK);
    WifiManager::GetInstance().HostSetConfigureNetworkSucceeds(true);
}

#if defined(__GNUC__) || defined(__clang__)
__attribute__((constructor))
#endif
static void host_preview_setup_ctor(void)
{
    host_preview_seed_networks();
}

}  // namespace
