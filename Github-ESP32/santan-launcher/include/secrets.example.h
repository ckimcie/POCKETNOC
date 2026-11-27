#pragma once

// Copy this file to include/secrets.h and fill it in. secrets.h is git-ignored.

#define WIFI_SSID   "your-wifi-name"
#define WIFI_PASS   "your-wifi-password"

// GitHub account to show.
#define GITHUB_USER "collinskimcie"

// Optional personal access token (leave "" for public data only).
// Without a token GitHub allows 60 API requests per hour per IP, which is plenty
// (the launcher makes 3 requests every 10 minutes). A token raises the limit.
// Use a fine-grained token with read-only access, and never commit this file.
#define GITHUB_TOKEN ""
