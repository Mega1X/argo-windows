// Signing Argo's identity package on the PC it runs on. Windows registers a package only when its signature is
// trusted, and a package with external location has no files of its own, so each PC makes a key of its own for it:
// a self-signed certificate "CN=Argo Local Package" in the person's own store, trusted only by that person (their
// Trusted People store, which asks nothing). Its private key never leaves the PC and signs nothing else.
#pragma once

#include <windows.h>
#include <wincrypt.h>

#include <string>

namespace argo::model {

// The package's publisher, which is the certificate's subject.
inline constexpr wchar_t kPublisher[] = L"CN=Argo Local Package";

// The person's certificate for Argo's package, made (and trusted) when it isn't there yet. nullptr with `error`.
// Free it with CertFreeCertificateContext.
PCCERT_CONTEXT LocalCertificate(std::string* error);

// Windows' package installer trusts a self-signed key only from the PC's own Trusted People store, which takes an
// administrator: Windows asks once (UAC) for argo-identity.exe to add the certificate there, and only Argo's own
// certificate can be added that way (TrustCertificateFile). True when it's trusted.
bool TrustForPackages(PCCERT_CONTEXT certificate, std::string* error);
// The elevated half of TrustForPackages: adds the certificate in `path` (DER) to the PC's Trusted People store when
// it is Argo's. 0 when it worked.
int TrustCertificateFile(const std::wstring& path, const std::wstring& thumbprint);

// Signs the package at `path` in place with `certificate`, as SignTool signs a package (SHA-256), with Windows' own
// mssign32.dll and its package signer.
bool SignPackage(const std::wstring& path, PCCERT_CONTEXT certificate, std::string* error);

// Takes every Argo certificate out of the person's stores (and the PC's, when allowed) and deletes its key.
void RemoveCertificates();

// "0x80070005: Access is denied." for an HRESULT.
std::string Describe(HRESULT hr);

}  // namespace argo::model
