// Where QuasiOS updates are published: a GitHub repository, "owner/repo".
// The boards look there for a newer version (Apps > Tools > Firmware Update, and
// once a day by themselves when on a Wi-Fi with internet); the developer
// publishes with  python3 tools/release.py  (it reads this line too).
// Empty: no updates from the internet (choosing the file by hand still works).
// The repository must be public: the boards ask without an account.
#pragma once
static const char *UPDATE_REPO = "Zapirio/QuasiOS";
