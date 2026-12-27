#pragma once
// The wired uplink: the S31's own Ethernet MAC and the board's YT8531 PHY
// (RGMII). Owns DHCP and SNTP; the gateway only asks ethLinkReady().

// Brings the port up. Returns false if the driver could not be installed; an
// unplugged cable is not an error, the link comes up when it is plugged in.
bool ethLinkBegin();

// True while the port has an IP address.
bool ethLinkReady();
