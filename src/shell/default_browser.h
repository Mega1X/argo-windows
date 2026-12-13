// Set as Default Browser on Windows: whether Argo's installer registered it with Windows (RegisteredApplications) and
// whether it already opens web links (the https UserChoice), and Windows Settings' page for choosing it.
#pragma once

#include <string>

namespace argo {

// The installer registered Argo (as "Argo", for this user or every user).
bool ArgoRegistered();
// Windows opens https links with Argo.
bool ArgoIsDefault();
// Opens `address` (an ms-settings: page); false when Windows didn't.
bool OpenWindowsSettings(const std::string& address);

}  // namespace argo
