// argo-speak.exe: Argo Speak's ears (the Mac's ArgoWhisperModel and ArgoWhisperRecording). It records the microphone
// while Argo asks it to and hears the words with OpenAI's Whisper Tiny English model through whisper.cpp, on this PC:
// the recording stays in memory and is gone when it ends, and nothing heard is sent anywhere. The model is downloaded
// once, when the person asks for it in Settings, from the revision the Mac pins, and checked against its digest
// before every use.
//
//   argo-speak --status <model>                 {"model":"ready"|"missing"|"bad","avx2":true|false}
//   argo-speak --install <model>                "progress 0.42" lines, then {"ok":true} or {"ok":false,"error":…}
//   argo-speak --listen <model> [--wav <file>]  "ready", then "level 0.42" lines while it records; a line "stop" on
//                                               its input ends the recording and {"ok":true,"text":…} or
//                                               {"ok":false,"error":…} follows; "cancel" or the input's end throws
//                                               the recording away. --wav takes a 16 kHz mono recording for checks.
//   argo-speak --transcribe <model> <wav>       {"ok":…} for a recording on disk, for checks
//
// Errors are the Mac's: model (missing), badModel, noSpeech, badAudio, inference, deadline, plus microphone and cpu.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <mutex>
#include <optional>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "sha256.h"
#include "whisper.h"

#if defined(_WIN32)
#include <windows.h>
#include <mmsystem.h>
#include <winhttp.h>
#endif

namespace {

namespace fs = std::filesystem;

// The model the Mac pins (Sources/Argo/Services/ArgoWhisperModel.swift): whisper.cpp's conversion of Whisper Tiny
// English, at a fixed revision, with its size and SHA-256.
constexpr const char* kHost = "huggingface.co";
constexpr const char* kPath =
    "/ggerganov/whisper.cpp/resolve/5359861c739e955e79d9a303bcbc70fb988958b1/ggml-tiny.en.bin?download=true";
constexpr long long kModelBytes = 77'704'715;
constexpr const char* kModelSha256 = "921e4cf8686fdd993dcd081a5da5b6c365bfde1162e72b08d75ac75289920b1f";

constexpr const char* kLicenses = R"(OpenAI Whisper model weights
MIT License

Copyright (c) 2022 OpenAI

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
)";

// 16 kHz mono, at most five minutes (the Mac's ArgoWhisperRecording.maximumMinutes).
constexpr int kRate = 16000;
constexpr size_t kLimit = size_t{5} * 60 * kRate;
// A recording is speech only if enough of it is louder than a whisper of noise (the Mac's numbers).
constexpr int kAudibleLevel = 140;
constexpr int kAudibleSamples = 400;
// Whisper gets this long to hear a recording.
constexpr auto kDeadline = std::chrono::seconds(90);

std::mutex g_out;

void Say(const std::string& line) {
  std::lock_guard<std::mutex> lock(g_out);
  std::fwrite(line.data(), 1, line.size(), stdout);
  std::fputc('\n', stdout);
  std::fflush(stdout);
}

std::string Quoted(const std::string& text) {
  std::string out = "\"";
  for (unsigned char c : text) {
    switch (c) {
      case '"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\n': out += "\\n"; break;
      case '\r': out += "\\r"; break;
      case '\t': out += "\\t"; break;
      default:
        if (c < 0x20) {
          char escaped[8];
          std::snprintf(escaped, sizeof escaped, "\\u%04x", c);
          out += escaped;
        } else {
          out += static_cast<char>(c);
        }
    }
  }
  return out + "\"";
}

void Failed(const std::string& error) { Say("{\"ok\":false,\"error\":" + Quoted(error) + "}"); }

bool HasAvx2() {
#if defined(_WIN32) && (defined(_M_X64) || defined(_M_IX86))
  // PF_AVX2_INSTRUCTIONS_AVAILABLE; whisper.cpp is built for x86-64 with AVX2, FMA and F16C (GGML_NATIVE off).
  return IsProcessorFeaturePresent(40) != 0;
#elif defined(__x86_64__) || defined(__i386__)
  __builtin_cpu_init();
  return __builtin_cpu_supports("avx2");
#else
  return true;
#endif
}

// The model file's bytes when they are the pinned ones.
enum class Model { kReady, kMissing, kBad };
Model ReadModel(const fs::path& path, std::vector<char>* bytes) {
  std::error_code error;
  if (!fs::exists(path, error)) return Model::kMissing;
  if (static_cast<long long>(fs::file_size(path, error)) != kModelBytes || error) return Model::kBad;
  std::ifstream in(path, std::ios::binary);
  if (!in) return Model::kBad;
  std::vector<char> data(static_cast<size_t>(kModelBytes));
  in.read(data.data(), static_cast<std::streamsize>(data.size()));
  if (in.gcount() != static_cast<std::streamsize>(data.size())) return Model::kBad;
  argo::speak::Sha256 digest;
  digest.Update(data.data(), data.size());
  if (digest.Hex() != kModelSha256) return Model::kBad;
  if (bytes) *bytes = std::move(data);
  return Model::kReady;
}

const char* ModelName(Model model) {
  switch (model) {
    case Model::kReady: return "ready";
    case Model::kMissing: return "missing";
    case Model::kBad: return "bad";
  }
  return "bad";
}

// What has been recorded, and how loud it was.
struct Recording {
  std::vector<int16_t> samples;
  int audible = 0;
  bool failed = false;

  // Adds `count` samples and reports their level; true once five minutes are full.
  bool Add(const int16_t* data, size_t count) {
    const size_t room = kLimit - samples.size();
    const size_t take = std::min(room, count);
    double sum = 0;
    for (size_t i = 0; i < take; ++i) {
      if (audible < kAudibleSamples && std::abs(int{data[i]}) > kAudibleLevel) ++audible;
      const double v = data[i] / 32768.0;
      sum += v * v;
    }
    samples.insert(samples.end(), data, data + take);
    if (take) {
      // The Mac's level line: -50 dB and below is nothing, 0 dB is full.
      const double rms = std::sqrt(sum / static_cast<double>(take));
      const double decibels = 20 * std::log10(std::max(rms, 0.00001));
      char line[32];
      std::snprintf(line, sizeof line, "level %.3f", std::clamp((decibels + 50) / 50, 0.0, 1.0));
      Say(line);
    }
    return samples.size() >= kLimit;
  }
};

// A 16 kHz, mono, 16-bit WAV file's samples; nullopt for anything else.
std::optional<std::vector<int16_t>> ReadWave(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return std::nullopt;
  std::vector<char> file((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
  auto u32 = [&](size_t at) {
    return static_cast<uint32_t>(static_cast<uint8_t>(file[at])) | static_cast<uint32_t>(static_cast<uint8_t>(file[at + 1])) << 8 |
           static_cast<uint32_t>(static_cast<uint8_t>(file[at + 2])) << 16 |
           static_cast<uint32_t>(static_cast<uint8_t>(file[at + 3])) << 24;
  };
  auto u16 = [&](size_t at) {
    return static_cast<uint16_t>(static_cast<uint8_t>(file[at]) | static_cast<uint8_t>(file[at + 1]) << 8);
  };
  if (file.size() < 12 || std::memcmp(file.data(), "RIFF", 4) != 0 || std::memcmp(file.data() + 8, "WAVE", 4) != 0) {
    return std::nullopt;
  }
  bool format = false;
  size_t at = 12;
  while (at + 8 <= file.size()) {
    const uint32_t size = u32(at + 4);
    const size_t body = at + 8;
    if (body + size > file.size()) return std::nullopt;
    if (std::memcmp(file.data() + at, "fmt ", 4) == 0 && size >= 16) {
      format = u16(body) == 1 && u16(body + 2) == 1 && u32(body + 4) == kRate && u16(body + 14) == 16;
      if (!format) return std::nullopt;
    } else if (std::memcmp(file.data() + at, "data", 4) == 0 && format) {
      std::vector<int16_t> samples(size / 2);
      for (size_t i = 0; i < samples.size(); ++i) samples[i] = static_cast<int16_t>(u16(body + i * 2));
      return samples;
    }
    at = body + size + (size & 1);
  }
  return std::nullopt;
}

// What Whisper heard in `samples`, with the model's bytes.
void Transcribe(std::vector<char>& model, const std::vector<int16_t>& samples) {
  whisper_context_params context_params = whisper_context_default_params();
  context_params.use_gpu = false;
  whisper_context* context = whisper_init_from_buffer_with_params(model.data(), model.size(), context_params);
  if (!context) {
    Failed("badModel");
    return;
  }
  std::vector<float> audio(samples.size());
  for (size_t i = 0; i < samples.size(); ++i) audio[i] = samples[i] / 32768.0f;
  whisper_full_params params = whisper_full_default_params(WHISPER_SAMPLING_GREEDY);
  params.language = "en";
  params.translate = false;
  params.no_context = true;
  params.no_timestamps = true;
  params.print_special = false;
  params.print_progress = false;
  params.print_realtime = false;
  params.print_timestamps = false;
  params.suppress_blank = true;
  params.n_threads = static_cast<int>(std::clamp(std::thread::hardware_concurrency(), 1u, 4u));
  static std::chrono::steady_clock::time_point deadline;
  static std::atomic<bool> late{false};
  deadline = std::chrono::steady_clock::now() + kDeadline;
  params.abort_callback = [](void*) {
    if (std::chrono::steady_clock::now() < deadline) return false;
    late = true;
    return true;
  };
  const int result = whisper_full(context, params, audio.data(), static_cast<int>(audio.size()));
  if (result != 0) {
    whisper_free(context);
    Failed(late ? "deadline" : "inference");
    return;
  }
  std::string text;
  const int segments = whisper_full_n_segments(context);
  for (int i = 0; i < segments; ++i) {
    if (const char* piece = whisper_full_get_segment_text(context, i)) text += piece;
  }
  whisper_free(context);
  Say("{\"ok\":true,\"text\":" + Quoted(text) + "}");
}

// Whether `recording` is speech, then what Whisper heard in it.
void Hear(std::thread& checking, Model& model, std::vector<char>& bytes, const Recording& recording) {
  if (checking.joinable()) checking.join();
  if (recording.failed || recording.samples.empty()) return Failed("badAudio");
  if (recording.audible < kAudibleSamples) return Failed("noSpeech");
  if (model == Model::kMissing) return Failed("model");
  if (model == Model::kBad) return Failed("badModel");
  Transcribe(bytes, recording.samples);
}

// What Argo wrote on the input: 1 stop, 2 cancel (or the input ended).
std::atomic<int> g_command{0};

void WatchInput() {
  std::thread([]() {
    std::string line;
    while (std::getline(std::cin, line)) {
      while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
      if (line == "stop") {
        int idle = 0;
        g_command.compare_exchange_strong(idle, 1);
      } else if (line == "cancel") {
        g_command = 2;
        return;
      }
    }
    // Argo went away without a word: thrown away, unless it had already said stop.
    int idle = 0;
    g_command.compare_exchange_strong(idle, 2);
  }).detach();
}

#if defined(_WIN32)
// Records the default microphone at 16 kHz mono (Windows converts) until Argo says stop or cancel or five minutes
// are full; false when the microphone can't be opened.
bool RecordMicrophone(Recording& recording) {
  WAVEFORMATEX format{};
  format.wFormatTag = WAVE_FORMAT_PCM;
  format.nChannels = 1;
  format.nSamplesPerSec = kRate;
  format.wBitsPerSample = 16;
  format.nBlockAlign = 2;
  format.nAvgBytesPerSec = kRate * 2;
  HANDLE ready = CreateEventW(nullptr, FALSE, FALSE, nullptr);
  HWAVEIN microphone = nullptr;
  if (!ready || waveInOpen(&microphone, WAVE_MAPPER, &format, reinterpret_cast<DWORD_PTR>(ready), 0,
                           CALLBACK_EVENT) != MMSYSERR_NOERROR) {
    if (ready) CloseHandle(ready);
    return false;
  }
  // Eight buffers of 50 ms: the level line moves 20 times a second.
  constexpr int kBuffers = 8;
  constexpr int kSamples = kRate / 20;
  std::vector<std::vector<int16_t>> memory(kBuffers, std::vector<int16_t>(kSamples));
  std::vector<WAVEHDR> headers(kBuffers);
  for (int i = 0; i < kBuffers; ++i) {
    headers[i] = WAVEHDR{};
    headers[i].lpData = reinterpret_cast<LPSTR>(memory[i].data());
    headers[i].dwBufferLength = kSamples * 2;
    waveInPrepareHeader(microphone, &headers[i], sizeof(WAVEHDR));
    waveInAddBuffer(microphone, &headers[i], sizeof(WAVEHDR));
  }
  if (waveInStart(microphone) != MMSYSERR_NOERROR) {
    waveInReset(microphone);
    for (WAVEHDR& header : headers) waveInUnprepareHeader(microphone, &header, sizeof(WAVEHDR));
    waveInClose(microphone);
    CloseHandle(ready);
    return false;
  }
  Say("ready");
  int next = 0;
  bool full = false;
  auto take = [&](bool requeue) {
    while (headers[next].dwFlags & WHDR_DONE) {
      WAVEHDR& header = headers[next];
      if (!full && g_command != 2) {
        full = recording.Add(memory[next].data(), header.dwBytesRecorded / 2);
      }
      header.dwFlags &= ~WHDR_DONE;
      if (requeue) waveInAddBuffer(microphone, &header, sizeof(WAVEHDR));
      next = (next + 1) % kBuffers;
    }
  };
  while (g_command == 0 && !full) {
    WaitForSingleObject(ready, 100);
    take(true);
  }
  waveInStop(microphone);
  waveInReset(microphone);
  take(false);
  for (WAVEHDR& header : headers) waveInUnprepareHeader(microphone, &header, sizeof(WAVEHDR));
  waveInClose(microphone);
  CloseHandle(ready);
  return true;
}
#else
bool RecordMicrophone(Recording&) { return false; }
#endif

int Listen(const fs::path& model_path, const std::optional<fs::path>& wave) {
  // The model is read and checked while the person speaks.
  Model model = Model::kMissing;
  std::vector<char> bytes;
  std::thread checking([&]() { model = ReadModel(model_path, &bytes); });
  WatchInput();
  Recording recording;
  if (wave) {
    const std::optional<std::vector<int16_t>> samples = ReadWave(*wave);
    Say("ready");
    if (!samples) {
      recording.failed = true;
    } else {
      for (size_t at = 0; at < samples->size(); at += kRate / 20) {
        if (recording.Add(samples->data() + at, std::min<size_t>(kRate / 20, samples->size() - at))) break;
      }
    }
    while (g_command == 0) std::this_thread::sleep_for(std::chrono::milliseconds(20));
  } else if (!RecordMicrophone(recording)) {
    checking.join();
    Failed("microphone");
    return 0;
  }
  if (g_command == 2) {
    // Thrown away: nothing more is said, and the recording goes with the process.
    checking.join();
    return 0;
  }
  Hear(checking, model, bytes, recording);
  return 0;
}

#if defined(_WIN32)
std::wstring Wide(const std::string& text) {
  if (text.empty()) return std::wstring();
  const int length = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
  std::wstring out(static_cast<size_t>(length), L'\0');
  MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), length);
  return out;
}

// Downloads the pinned model beside `model` and puts it in place once its size and digest are right. Errors are words
// for Settings.
int Install(const fs::path& model) {
  std::error_code error;
  fs::create_directories(model.parent_path(), error);
  fs::path part = model;
  part += ".part";
  fs::remove(part, error);
  HINTERNET session = WinHttpOpen(L"Argo", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME,
                                  WINHTTP_NO_PROXY_BYPASS, 0);
  if (!session) {
    session = WinHttpOpen(L"Argo", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
  }
  HINTERNET connection = session ? WinHttpConnect(session, Wide(kHost).c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0) : nullptr;
  HINTERNET request = connection ? WinHttpOpenRequest(connection, L"GET", Wide(kPath).c_str(), nullptr,
                                                      WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
                                                      WINHTTP_FLAG_SECURE)
                                 : nullptr;
  auto close = [&]() {
    if (request) WinHttpCloseHandle(request);
    if (connection) WinHttpCloseHandle(connection);
    if (session) WinHttpCloseHandle(session);
  };
  if (!request) {
    close();
    Failed("no connection");
    return 0;
  }
  // No cookies go with it or come back.
  DWORD feature = WINHTTP_DISABLE_COOKIES;
  WinHttpSetOption(request, WINHTTP_OPTION_DISABLE_FEATURE, &feature, sizeof feature);
  if (!WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
      !WinHttpReceiveResponse(request, nullptr)) {
    close();
    Failed("no connection");
    return 0;
  }
  DWORD status = 0;
  DWORD size = sizeof status;
  WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
                      &status, &size, WINHTTP_NO_HEADER_INDEX);
  if (status != 200) {
    close();
    Failed("HTTP " + std::to_string(status));
    return 0;
  }
  std::ofstream out(part, std::ios::binary | std::ios::trunc);
  if (!out) {
    close();
    Failed("couldn\xE2\x80\x99t save it");
    return 0;
  }
  argo::speak::Sha256 digest;
  long long got = 0;
  int shown = -1;
  std::vector<char> buffer(1 << 16);
  bool broken = false;
  while (true) {
    DWORD read = 0;
    if (!WinHttpReadData(request, buffer.data(), static_cast<DWORD>(buffer.size()), &read)) {
      broken = true;
      break;
    }
    if (read == 0) break;
    got += read;
    if (got > kModelBytes) break;
    digest.Update(buffer.data(), read);
    out.write(buffer.data(), read);
    const int percent = static_cast<int>(got * 100 / kModelBytes);
    if (percent != shown) {
      shown = percent;
      char line[32];
      std::snprintf(line, sizeof line, "progress %.2f", got / static_cast<double>(kModelBytes));
      Say(line);
    }
  }
  close();
  out.close();
  if (broken || !out) {
    fs::remove(part, error);
    Failed(broken ? "the connection broke" : "couldn\xE2\x80\x99t save it");
    return 0;
  }
  if (got != kModelBytes || digest.Hex() != kModelSha256) {
    fs::remove(part, error);
    Failed("the file didn\xE2\x80\x99t match");
    return 0;
  }
  std::ofstream(model.parent_path() / "Whisper-Licenses.txt", std::ios::binary | std::ios::trunc) << kLicenses;
  fs::rename(part, model, error);
  if (error) {
    fs::remove(part, error);
    Failed("couldn\xE2\x80\x99t save it");
    return 0;
  }
  Say("{\"ok\":true}");
  return 0;
}
#else
int Install(const fs::path&) {
  Failed("not on this system");
  return 0;
}
#endif

int Run(const std::vector<std::string>& flags, const std::vector<fs::path>& paths) {
  // whisper.cpp says nothing on Argo's lines.
  whisper_log_set([](ggml_log_level, const char*, void*) {}, nullptr);
  const std::string command = flags.empty() ? std::string() : flags[0];
  if (command == "--status" && paths.size() >= 1) {
    Say(std::string("{\"model\":\"") + ModelName(ReadModel(paths[0], nullptr)) + "\",\"avx2\":" +
        (HasAvx2() ? "true" : "false") + "}");
    return 0;
  }
  if (command == "--install" && paths.size() >= 1) return Install(paths[0]);
  if ((command == "--listen" || command == "--transcribe") && !HasAvx2()) {
    Failed("cpu");
    return 0;
  }
  if (command == "--listen" && paths.size() >= 1) {
    const bool wave = std::find(flags.begin(), flags.end(), "--wav") != flags.end() && paths.size() >= 2;
    return Listen(paths[0], wave ? std::optional<fs::path>(paths[1]) : std::nullopt);
  }
  if (command == "--transcribe" && paths.size() >= 2) {
    Model model = Model::kMissing;
    std::vector<char> bytes;
    std::thread checking([&]() { model = ReadModel(paths[0], &bytes); });
    Recording recording;
    const std::optional<std::vector<int16_t>> samples = ReadWave(paths[1]);
    if (!samples) {
      recording.failed = true;
    } else {
      recording.Add(samples->data(), samples->size());
    }
    Hear(checking, model, bytes, recording);
    return 0;
  }
  std::fprintf(stderr,
               "usage: argo-speak --status <model> | --install <model> | --listen <model> [--wav <file>] | "
               "--transcribe <model> <wav>\n");
  return 2;
}

}  // namespace

#if defined(_WIN32)
int wmain(int argc, wchar_t** argv) {
  std::vector<std::string> flags;
  std::vector<fs::path> paths;
  for (int i = 1; i < argc; ++i) {
    const std::wstring arg = argv[i];
    if (arg.rfind(L"--", 0) == 0) {
      std::string flag;
      for (wchar_t c : arg) flag += c < 0x80 ? static_cast<char>(c) : '?';
      flags.push_back(flag);
    } else {
      paths.emplace_back(arg);
    }
  }
  return Run(flags, paths);
}
#else
int main(int argc, char** argv) {
  std::vector<std::string> flags;
  std::vector<fs::path> paths;
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg.rfind("--", 0) == 0) {
      flags.push_back(arg);
    } else {
      paths.emplace_back(arg);
    }
  }
  return Run(flags, paths);
}
#endif
