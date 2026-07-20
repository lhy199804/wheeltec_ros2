# Runtime assets

This repository keeps the ROS 2 source code, documentation, and sanitized
configuration examples in Git. Large vendor/runtime files are intentionally
excluded, including speech model files (`.jet`/`.bin`), native shared libraries
(`.so`), generated executables, and test media.

The excluded files remain in the original local workspace. A fresh clone must
obtain the matching runtime assets from the relevant vendor SDK before using
the speech modules.

Copy the committed `*.example.*` configuration files to their corresponding
local filenames and supply credentials locally. Credential-bearing files are
ignored by Git and must not be committed.
