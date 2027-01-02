#include "signing.h"

#include <bcrypt.h>
#include <ncrypt.h>
#include <objbase.h>
#include <shellapi.h>

#include <cstdio>
#include <vector>

namespace argo::model {

namespace {

// mssign32.dll's signer, as Microsoft's "How to programmatically sign an app package" declares it (no SDK header
// has these).
struct SIGNER_FILE_INFO {
  DWORD cbSize;
  LPCWSTR pwszFileName;
  HANDLE hFile;
};
struct SIGNER_BLOB_INFO;
struct SIGNER_SUBJECT_INFO {
  DWORD cbSize;
  DWORD* pdwIndex;
  DWORD dwSubjectChoice;
  union {
    SIGNER_FILE_INFO* pSignerFileInfo;
    SIGNER_BLOB_INFO* pSignerBlobInfo;
  };
};
struct SIGNER_CERT_STORE_INFO {
  DWORD cbSize;
  PCCERT_CONTEXT pSigningCert;
  DWORD dwCertPolicy;
  HCERTSTORE hCertStore;
};
struct SIGNER_SPC_CHAIN_INFO;
struct SIGNER_CERT {
  DWORD cbSize;
  DWORD dwCertChoice;
  union {
    LPCWSTR pwszSpcFile;
    SIGNER_CERT_STORE_INFO* pCertStoreInfo;
    SIGNER_SPC_CHAIN_INFO* pSpcChainInfo;
  };
  HWND hwnd;
};
struct SIGNER_ATTR_AUTHCODE;
struct SIGNER_SIGNATURE_INFO {
  DWORD cbSize;
  ALG_ID algidHash;
  DWORD dwAttrChoice;
  union {
    SIGNER_ATTR_AUTHCODE* pAttrAuthcode;
  };
  PCRYPT_ATTRIBUTES psAuthenticated;
  PCRYPT_ATTRIBUTES psUnauthenticated;
};
struct SIGNER_PROVIDER_INFO;
struct SIGNER_CONTEXT {
  DWORD cbSize;
  DWORD cbBlob;
  BYTE* pbBlob;
};
struct SIGNER_SIGN_EX2_PARAMS {
  DWORD dwFlags;
  SIGNER_SUBJECT_INFO* pSubjectInfo;
  SIGNER_CERT* pSigningCert;
  SIGNER_SIGNATURE_INFO* pSignatureInfo;
  SIGNER_PROVIDER_INFO* pProviderInfo;
  DWORD dwTimestampFlags;
  PCSTR pszAlgorithmOid;
  PCWSTR pwszTimestampURL;
  PCRYPT_ATTRIBUTES pCryptAttrs;
  PVOID pSipData;
  SIGNER_CONTEXT** pSignerContext;
  PVOID pCryptoPolicy;
  PVOID pReserved;
};
struct APPX_SIP_CLIENT_DATA {
  SIGNER_SIGN_EX2_PARAMS* pSignerParams;
  IUnknown* pAppxSipState;
};
constexpr DWORD kSignerSubjectFile = 0x01;
constexpr DWORD kSignerCertStore = 0x02;
constexpr DWORD kSignerCertPolicyChain = 0x02;
constexpr DWORD kSignerNoAttr = 0x00;

using SignerSignEx2Fn = HRESULT(WINAPI*)(DWORD, SIGNER_SUBJECT_INFO*, SIGNER_CERT*, SIGNER_SIGNATURE_INFO*,
                                         SIGNER_PROVIDER_INFO*, DWORD, PCSTR, PCWSTR, PCRYPT_ATTRIBUTES, PVOID,
                                         SIGNER_CONTEXT**, PVOID, PVOID);
using SignerFreeSignerContextFn = HRESULT(WINAPI*)(SIGNER_CONTEXT*);

HCERTSTORE OpenStore(const wchar_t* name) {
  return CertOpenStore(CERT_STORE_PROV_SYSTEM_W, 0, 0, CERT_SYSTEM_STORE_CURRENT_USER, name);
}

HCERTSTORE OpenMachineStore(const wchar_t* name, bool write) {
  return CertOpenStore(CERT_STORE_PROV_SYSTEM_W, 0, 0,
                       CERT_SYSTEM_STORE_LOCAL_MACHINE | (write ? 0 : CERT_STORE_READONLY_FLAG), name);
}

bool Elevated() {
  HANDLE token = nullptr;
  if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
  TOKEN_ELEVATION elevation{};
  DWORD size = 0;
  const bool elevated =
      GetTokenInformation(token, TokenElevation, &elevation, sizeof elevation, &size) && elevation.TokenIsElevated;
  CloseHandle(token);
  return elevated;
}

bool MachineTrusts(PCCERT_CONTEXT certificate) {
  HCERTSTORE store = OpenMachineStore(L"TrustedPeople", false);
  if (!store) return false;
  PCCERT_CONTEXT found = CertFindCertificateInStore(store, X509_ASN_ENCODING, 0, CERT_FIND_EXISTING, certificate,
                                                    nullptr);
  if (found) CertFreeCertificateContext(found);
  CertCloseStore(store, 0);
  return found != nullptr;
}

bool AddToMachine(const BYTE* bytes, DWORD size) {
  HCERTSTORE store = OpenMachineStore(L"TrustedPeople", true);
  if (!store) return false;
  const bool added = CertAddEncodedCertificateToStore(store, X509_ASN_ENCODING, bytes, size,
                                                      CERT_STORE_ADD_USE_EXISTING, nullptr);
  CertCloseStore(store, 0);
  return added;
}

// Whether `certificate` is one of Argo's: its subject is exactly the package's publisher.
bool IsArgos(PCCERT_CONTEXT certificate) {
  wchar_t name[256] = {};
  if (!CertNameToStrW(X509_ASN_ENCODING, &certificate->pCertInfo->Subject, CERT_X500_NAME_STR, name,
                      static_cast<DWORD>(std::size(name)))) {
    return false;
  }
  return std::wstring(name) == kPublisher;
}

bool StillValid(PCCERT_CONTEXT certificate) {
  FILETIME now;
  GetSystemTimeAsFileTime(&now);
  // A month to spare, so a signature made now doesn't outlive it by surprise.
  ULARGE_INTEGER soon;
  soon.LowPart = now.dwLowDateTime;
  soon.HighPart = now.dwHighDateTime;
  soon.QuadPart += 30ULL * 24 * 3600 * 10'000'000ULL;
  FILETIME later{soon.LowPart, soon.HighPart};
  return CompareFileTime(&certificate->pCertInfo->NotAfter, &later) > 0;
}

bool HasKey(PCCERT_CONTEXT certificate) {
  HCRYPTPROV_OR_NCRYPT_KEY_HANDLE key = 0;
  DWORD spec = 0;
  BOOL free_key = FALSE;
  if (!CryptAcquireCertificatePrivateKey(certificate, CRYPT_ACQUIRE_SILENT_FLAG | CRYPT_ACQUIRE_ONLY_NCRYPT_KEY_FLAG,
                                         nullptr, &key, &spec, &free_key)) {
    return false;
  }
  if (free_key) NCryptFreeObject(key);
  return true;
}

// The certificate's SHA-256 in hex; empty where it can't be worked out.
std::wstring Thumbprint(PCCERT_CONTEXT certificate) {
  BYTE hash[32] = {};
  DWORD size = sizeof hash;
  if (!CryptHashCertificate2(BCRYPT_SHA256_ALGORITHM, 0, nullptr, certificate->pbCertEncoded,
                             certificate->cbCertEncoded, hash, &size)) {
    return std::wstring();
  }
  std::wstring hex;
  for (DWORD i = 0; i < size; ++i) {
    hex += L"0123456789abcdef"[hash[i] >> 4];
    hex += L"0123456789abcdef"[hash[i] & 15];
  }
  return hex;
}

std::vector<BYTE> Encode(LPCSTR type, const void* value) {
  DWORD size = 0;
  if (!CryptEncodeObject(X509_ASN_ENCODING, type, value, nullptr, &size)) return {};
  std::vector<BYTE> bytes(size);
  if (!CryptEncodeObject(X509_ASN_ENCODING, type, value, bytes.data(), &size)) return {};
  bytes.resize(size);
  return bytes;
}

std::wstring NewKeyName() {
  GUID guid;
  CoCreateGuid(&guid);
  wchar_t text[64];
  StringFromGUID2(guid, text, static_cast<int>(std::size(text)));
  return std::wstring(L"Argo Local Package ") + text;
}

// A new certificate with a new key, in the person's own store.
PCCERT_CONTEXT MakeCertificate(HCERTSTORE my, std::string* error) {
  NCRYPT_PROV_HANDLE provider = 0;
  SECURITY_STATUS status = NCryptOpenStorageProvider(&provider, MS_KEY_STORAGE_PROVIDER, 0);
  if (status != ERROR_SUCCESS) {
    *error = "key storage: " + Describe(status);
    return nullptr;
  }
  const std::wstring name = NewKeyName();
  NCRYPT_KEY_HANDLE key = 0;
  status = NCryptCreatePersistedKey(provider, &key, NCRYPT_RSA_ALGORITHM, name.c_str(), 0, 0);
  if (status == ERROR_SUCCESS) {
    DWORD bits = 2048;
    status = NCryptSetProperty(key, NCRYPT_LENGTH_PROPERTY, reinterpret_cast<PBYTE>(&bits), sizeof bits, 0);
  }
  if (status == ERROR_SUCCESS) status = NCryptFinalizeKey(key, NCRYPT_SILENT_FLAG);
  NCryptFreeObject(provider);
  if (status != ERROR_SUCCESS) {
    if (key) NCryptFreeObject(key);
    *error = "key: " + Describe(status);
    return nullptr;
  }

  BYTE subject_bytes[256];
  DWORD subject_size = sizeof subject_bytes;
  if (!CertStrToNameW(X509_ASN_ENCODING, kPublisher, CERT_X500_NAME_STR, nullptr, subject_bytes, &subject_size,
                      nullptr)) {
    NCryptDeleteKey(key, 0);
    *error = "subject: " + Describe(HRESULT_FROM_WIN32(GetLastError()));
    return nullptr;
  }
  CERT_NAME_BLOB subject{subject_size, subject_bytes};

  // Code signing only, not a certificate authority.
  LPSTR usages[] = {const_cast<LPSTR>(szOID_PKIX_KP_CODE_SIGNING)};
  CERT_ENHKEY_USAGE usage{1, usages};
  std::vector<BYTE> usage_bytes = Encode(X509_ENHANCED_KEY_USAGE, &usage);
  CERT_BASIC_CONSTRAINTS2_INFO constraints{FALSE, FALSE, 0};
  std::vector<BYTE> constraint_bytes = Encode(X509_BASIC_CONSTRAINTS2, &constraints);
  BYTE key_usage_byte = CERT_DIGITAL_SIGNATURE_KEY_USAGE;
  CRYPT_BIT_BLOB key_usage{1, &key_usage_byte, 0};
  std::vector<BYTE> key_usage_bytes = Encode(X509_KEY_USAGE, &key_usage);
  CERT_EXTENSION extensions[] = {
      {const_cast<LPSTR>(szOID_ENHANCED_KEY_USAGE), FALSE,
       {static_cast<DWORD>(usage_bytes.size()), usage_bytes.data()}},
      {const_cast<LPSTR>(szOID_BASIC_CONSTRAINTS2), TRUE,
       {static_cast<DWORD>(constraint_bytes.size()), constraint_bytes.data()}},
      {const_cast<LPSTR>(szOID_KEY_USAGE), TRUE, {static_cast<DWORD>(key_usage_bytes.size()), key_usage_bytes.data()}},
  };
  CERT_EXTENSIONS all{static_cast<DWORD>(std::size(extensions)), extensions};

  CRYPT_KEY_PROV_INFO provider_info{};
  provider_info.pwszContainerName = const_cast<LPWSTR>(name.c_str());
  provider_info.pwszProvName = const_cast<LPWSTR>(MS_KEY_STORAGE_PROVIDER);
  provider_info.dwProvType = 0;
  provider_info.dwKeySpec = 0;
  CRYPT_ALGORITHM_IDENTIFIER algorithm{const_cast<LPSTR>(szOID_RSA_SHA256RSA), {0, nullptr}};

  // From yesterday (clocks differ) for ten years.
  FILETIME now;
  GetSystemTimeAsFileTime(&now);
  ULARGE_INTEGER t;
  t.LowPart = now.dwLowDateTime;
  t.HighPart = now.dwHighDateTime;
  ULARGE_INTEGER from = t;
  from.QuadPart -= 24ULL * 3600 * 10'000'000ULL;
  ULARGE_INTEGER until = t;
  until.QuadPart += 3652ULL * 24 * 3600 * 10'000'000ULL;
  FILETIME from_file{from.LowPart, from.HighPart};
  FILETIME until_file{until.LowPart, until.HighPart};
  SYSTEMTIME start;
  SYSTEMTIME end;
  FileTimeToSystemTime(&from_file, &start);
  FileTimeToSystemTime(&until_file, &end);

  PCCERT_CONTEXT made =
      CertCreateSelfSignCertificate(key, &subject, 0, &provider_info, &algorithm, &start, &end, &all);
  NCryptFreeObject(key);
  if (!made) {
    *error = "certificate: " + Describe(HRESULT_FROM_WIN32(GetLastError()));
    return nullptr;
  }
  PCCERT_CONTEXT stored = nullptr;
  const BOOL added = CertAddCertificateContextToStore(my, made, CERT_STORE_ADD_REPLACE_EXISTING, &stored);
  CertFreeCertificateContext(made);
  if (!added) {
    *error = "store: " + Describe(HRESULT_FROM_WIN32(GetLastError()));
    return nullptr;
  }
  return stored;
}

}  // namespace

std::string Describe(HRESULT hr) {
  char code[16];
  std::snprintf(code, sizeof code, "0x%08lX", static_cast<unsigned long>(hr));
  char* text = nullptr;
  const DWORD length = FormatMessageA(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM |
                                          FORMAT_MESSAGE_IGNORE_INSERTS,
                                      nullptr, static_cast<DWORD>(hr), 0, reinterpret_cast<LPSTR>(&text), 0, nullptr);
  std::string result = code;
  if (length && text) {
    std::string message(text, length);
    while (!message.empty() && (message.back() == '\n' || message.back() == '\r' || message.back() == ' ')) {
      message.pop_back();
    }
    result += ": " + message;
  }
  if (text) LocalFree(text);
  return result;
}

PCCERT_CONTEXT LocalCertificate(std::string* error) {
  HCERTSTORE my = OpenStore(L"My");
  if (!my) {
    *error = "store: " + Describe(HRESULT_FROM_WIN32(GetLastError()));
    return nullptr;
  }
  PCCERT_CONTEXT found = nullptr;
  for (PCCERT_CONTEXT c = nullptr; (c = CertEnumCertificatesInStore(my, c)) != nullptr;) {
    if (IsArgos(c) && StillValid(c) && HasKey(c)) {
      found = CertDuplicateCertificateContext(c);
      CertFreeCertificateContext(c);
      break;
    }
  }
  if (!found) found = MakeCertificate(my, error);
  CertCloseStore(my, 0);
  if (!found) return nullptr;
  // Trusted by this person only, for packages: their Trusted People store (no prompt, unlike Trusted Root).
  HCERTSTORE trusted = OpenStore(L"TrustedPeople");
  const bool trusts = trusted && CertAddEncodedCertificateToStore(trusted, X509_ASN_ENCODING, found->pbCertEncoded,
                                                                  found->cbCertEncoded, CERT_STORE_ADD_USE_EXISTING,
                                                                  nullptr);
  if (!trusts) *error = "trust: " + Describe(HRESULT_FROM_WIN32(GetLastError()));
  if (trusted) CertCloseStore(trusted, 0);
  if (!trusts) {
    CertFreeCertificateContext(found);
    return nullptr;
  }
  return found;
}

bool TrustForPackages(PCCERT_CONTEXT certificate, std::string* error) {
  if (MachineTrusts(certificate)) return true;
  if (Elevated()) {
    if (AddToMachine(certificate->pbCertEncoded, certificate->cbCertEncoded)) return true;
    *error = "trust: " + Describe(HRESULT_FROM_WIN32(GetLastError()));
    return false;
  }
  // Windows asks the person, once: argo-identity.exe again, as administrator, with only the public certificate.
  wchar_t temp[MAX_PATH];
  if (!GetTempPathW(MAX_PATH, temp)) {
    *error = "trust: no temporary folder";
    return false;
  }
  const std::wstring file = std::wstring(temp) + L"argo-local-package.cer";
  HANDLE out = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  DWORD written = 0;
  const bool saved = out != INVALID_HANDLE_VALUE &&
                     WriteFile(out, certificate->pbCertEncoded, certificate->cbCertEncoded, &written, nullptr) &&
                     written == certificate->cbCertEncoded;
  if (out != INVALID_HANDLE_VALUE) CloseHandle(out);
  if (!saved) {
    *error = "trust: couldn't write " + std::string(file.begin(), file.end());
    return false;
  }
  wchar_t self[MAX_PATH];
  GetModuleFileNameW(nullptr, self, MAX_PATH);
  // The file lies where this person's other programs can change it, so the elevated run is told which certificate it
  // is for on its command line, which they can't.
  const std::wstring thumbprint = Thumbprint(certificate);
  if (thumbprint.empty()) {
    DeleteFileW(file.c_str());
    *error = "trust: no thumbprint";
    return false;
  }
  const std::wstring arguments = L"--trust \"" + file + L"\" " + thumbprint;
  SHELLEXECUTEINFOW run{};
  run.cbSize = sizeof run;
  run.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NO_CONSOLE;
  run.lpVerb = L"runas";
  run.lpFile = self;
  run.lpParameters = arguments.c_str();
  run.nShow = SW_HIDE;
  if (!ShellExecuteExW(&run) || !run.hProcess) {
    const DWORD failed = GetLastError();
    DeleteFileW(file.c_str());
    *error = failed == ERROR_CANCELLED ? "trust: declined" : "trust: " + Describe(HRESULT_FROM_WIN32(failed));
    return false;
  }
  WaitForSingleObject(run.hProcess, INFINITE);
  DWORD code = 1;
  GetExitCodeProcess(run.hProcess, &code);
  CloseHandle(run.hProcess);
  DeleteFileW(file.c_str());
  if (code != 0 || !MachineTrusts(certificate)) {
    *error = "trust: not added (" + std::to_string(code) + ")";
    return false;
  }
  return true;
}

int TrustCertificateFile(const std::wstring& path, const std::wstring& thumbprint) {
  HANDLE in = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
  if (in == INVALID_HANDLE_VALUE) return 3;
  std::vector<BYTE> bytes(16384);
  DWORD read = 0;
  const bool ok = ReadFile(in, bytes.data(), static_cast<DWORD>(bytes.size()), &read, nullptr);
  CloseHandle(in);
  if (!ok || read == 0) return 3;
  PCCERT_CONTEXT certificate = CertCreateCertificateContext(X509_ASN_ENCODING, bytes.data(), read);
  if (!certificate) return 4;
  // Only Argo's own certificate: this can't be used to trust anything else.
  const bool argos = IsArgos(certificate) && !thumbprint.empty() && Thumbprint(certificate) == thumbprint;
  const bool added = argos && AddToMachine(certificate->pbCertEncoded, certificate->cbCertEncoded);
  CertFreeCertificateContext(certificate);
  return !argos ? 5 : added ? 0 : 6;
}

bool SignPackage(const std::wstring& path, PCCERT_CONTEXT certificate, std::string* error) {
  HMODULE signer = LoadLibraryExW(L"mssign32.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
  if (!signer) {
    *error = "mssign32: " + Describe(HRESULT_FROM_WIN32(GetLastError()));
    return false;
  }
  auto sign = reinterpret_cast<SignerSignEx2Fn>(GetProcAddress(signer, "SignerSignEx2"));
  auto free_context = reinterpret_cast<SignerFreeSignerContextFn>(GetProcAddress(signer, "SignerFreeSignerContext"));
  if (!sign || !free_context) {
    FreeLibrary(signer);
    *error = "mssign32 has no SignerSignEx2";
    return false;
  }

  SIGNER_FILE_INFO file{sizeof(SIGNER_FILE_INFO), path.c_str(), nullptr};
  DWORD index = 0;
  SIGNER_SUBJECT_INFO subject{};
  subject.cbSize = sizeof subject;
  subject.pdwIndex = &index;
  subject.dwSubjectChoice = kSignerSubjectFile;
  subject.pSignerFileInfo = &file;
  SIGNER_CERT_STORE_INFO store_info{sizeof(SIGNER_CERT_STORE_INFO), certificate, kSignerCertPolicyChain, nullptr};
  SIGNER_CERT signing{};
  signing.cbSize = sizeof signing;
  signing.dwCertChoice = kSignerCertStore;
  signing.pCertStoreInfo = &store_info;
  SIGNER_SIGNATURE_INFO signature{};
  signature.cbSize = sizeof signature;
  signature.algidHash = CALG_SHA_256;
  signature.dwAttrChoice = kSignerNoAttr;

  SIGNER_CONTEXT* context = nullptr;
  SIGNER_SIGN_EX2_PARAMS params{};
  params.pSubjectInfo = &subject;
  params.pSigningCert = &signing;
  params.pSignatureInfo = &signature;
  params.pSignerContext = &context;
  APPX_SIP_CLIENT_DATA sip{&params, nullptr};
  params.pSipData = &sip;

  const HRESULT hr = sign(params.dwFlags, params.pSubjectInfo, params.pSigningCert, params.pSignatureInfo,
                          params.pProviderInfo, params.dwTimestampFlags, params.pszAlgorithmOid,
                          params.pwszTimestampURL, params.pCryptAttrs, params.pSipData, params.pSignerContext,
                          params.pCryptoPolicy, params.pReserved);
  if (sip.pAppxSipState) sip.pAppxSipState->Release();
  if (context) free_context(context);
  FreeLibrary(signer);
  if (FAILED(hr)) {
    *error = "sign: " + Describe(hr);
    return false;
  }
  return true;
}

void RemoveCertificates() {
  // The PC's copy, when this process may change it (an administrator's); a public certificate alone signs nothing.
  if (Elevated()) {
    if (HCERTSTORE machine = OpenMachineStore(L"TrustedPeople", true)) {
      for (PCCERT_CONTEXT c = nullptr; (c = CertEnumCertificatesInStore(machine, c)) != nullptr;) {
        if (IsArgos(c)) CertDeleteCertificateFromStore(CertDuplicateCertificateContext(c));
      }
      CertCloseStore(machine, 0);
    }
  }
  for (const wchar_t* name : {L"My", L"TrustedPeople"}) {
    HCERTSTORE store = OpenStore(name);
    if (!store) continue;
    for (PCCERT_CONTEXT c = nullptr; (c = CertEnumCertificatesInStore(store, c)) != nullptr;) {
      if (!IsArgos(c)) continue;
      if (std::wstring(name) == L"My") {
        HCRYPTPROV_OR_NCRYPT_KEY_HANDLE key = 0;
        DWORD spec = 0;
        BOOL free_key = FALSE;
        if (CryptAcquireCertificatePrivateKey(c, CRYPT_ACQUIRE_SILENT_FLAG | CRYPT_ACQUIRE_ONLY_NCRYPT_KEY_FLAG,
                                              nullptr, &key, &spec, &free_key)) {
          // Deleting the key frees its handle.
          if (NCryptDeleteKey(key, 0) != ERROR_SUCCESS && free_key) NCryptFreeObject(key);
        }
      }
      CertDeleteCertificateFromStore(CertDuplicateCertificateContext(c));
    }
    CertCloseStore(store, 0);
  }
}

}  // namespace argo::model
