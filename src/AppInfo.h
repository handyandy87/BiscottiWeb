// The app's version and its one-line description. The version is what a release is tagged with,
// BiscottiWeb-vX.Y.Z, and each macro appears once in src. app.cmake reads the version for the About
// page and Settings.

#pragma once

#define WEBAPP_VERSION(text) inline constexpr const char* kAppVersion = text
#define WEBAPP_DESCRIPTION(text) inline constexpr const char* kAppDescription = text

namespace App {

WEBAPP_VERSION("v0.1.0");
WEBAPP_DESCRIPTION("A web browser for the Wii U on the Biscotti engine");

} // namespace App
