#pragma once

// Public half of the dedicated ROZA ECDSA P-256 signing key.
// Keep the private key outside Git and store it only as the GitHub Actions
// repository secret ROZA_OTA_SIGNING_KEY_PEM.
static const char ROZA_OTA_PUBLIC_KEY_PEM[] =
    "-----BEGIN PUBLIC KEY-----\n"
    "MFkwEwYHKoZIzj0CAQYIKoZIzj0DAQcDQgAEvqy9DqFj/vFEE5n3dC3bVOEGEu32\n"
    "2XXilxPyv7TSAPhPzjYx/6QGvtYMXKcypHMnud4zQ1l89gVvfFM2Iu3y2g==\n"
    "-----END PUBLIC KEY-----\n";
