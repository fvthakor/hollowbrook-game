#include "audio/audio_system.hpp"
#include <raymath.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>

namespace pf {

namespace {

constexpr int kRate = 44100;
constexpr float kTwoPi = 6.28318530718f;

std::string Resolve(const std::string& rel) {
  if (FileExists(rel.c_str())) return rel;
  if (FileExists(("../" + rel).c_str())) return "../" + rel;
  return "../../" + rel;
}

uint32_t g_noiseState = 0x1234567u;
float Noise() {  // white noise in -1..1
  g_noiseState = g_noiseState * 1664525u + 1013904223u;
  return static_cast<float>(g_noiseState >> 8) / 8388607.5f - 1.0f;
}

Wave MakeWave(int frames, const std::function<float(int)>& gen) {
  Wave w{};
  w.frameCount = static_cast<unsigned int>(frames);
  w.sampleRate = kRate;
  w.sampleSize = 16;
  w.channels = 1;
  auto* data = static_cast<int16_t*>(MemAlloc(static_cast<unsigned int>(frames) * sizeof(int16_t)));
  for (int i = 0; i < frames; ++i) {
    const float v = std::clamp(gen(i), -1.0f, 1.0f);
    data[i] = static_cast<int16_t>(v * 30000.0f);
  }
  w.data = data;
  return w;
}

float RightAmount(const Camera3D& cam, float x, float z) {
  const Vector3 fwd = Vector3Normalize(Vector3Subtract(cam.target, cam.position));
  const Vector3 right = Vector3Normalize(Vector3CrossProduct(fwd, cam.up));
  const float dx = x - cam.position.x, dz = z - cam.position.z;
  const float len = std::sqrt(dx * dx + dz * dz);
  if (len < 0.5f) return 0.0f;
  return (dx * right.x + dz * right.z) / len;
}

float Falloff(float d, float range) {
  const float t = std::clamp(1.0f - d / range, 0.0f, 1.0f);
  return t * t;
}

}  // namespace

AudioSystem::~AudioSystem() { Shutdown(); }

Sound AudioSystem::MakeSound(const Wave& w) const {
  Sound s = LoadSoundFromWave(w);
  UnloadWave(w);
  return s;
}

void AudioSystem::LoadOneShot(const std::string& key, const std::string& path) {
  const std::string p = Resolve(path);
  if (!FileExists(p.c_str())) return;
  oneShots_[key] = LoadSound(p.c_str());
}

bool AudioSystem::Init() {
  if (ready_) return true;
  InitAudioDevice();
  if (!IsAudioDeviceReady()) return false;
  SetMasterVolume(0.85f);

  // ---- recorded effects (sfx-kit, CC0)
  const char* const sfx[][2] = {
      {"crash_hard", "assets/sfx/impact-heavy-hard.wav"},   {"crash_med", "assets/sfx/impact-medium-hard.wav"},
      {"ped_hit", "assets/sfx/impact-light-hard.wav"},      {"bump", "assets/sfx/impact-light-firm.wav"},
      {"chime", "assets/sfx/notification-success-chime.wav"}, {"alert", "assets/sfx/notification-alert-clear.wav"},
      {"clear", "assets/sfx/notification-success-warm.wav"}, {"keys", "assets/sfx/mechanical-lock-light.wav"},
      {"latch_heavy", "assets/sfx/mechanical-latch-heavy.wav"}, {"door", "assets/sfx/mechanical-latch-light.wav"},
      {"phone", "assets/sfx/phone-ring-modern.wav"},        {"money", "assets/sfx/money-register.wav"},
      {"wasted", "assets/sfx/cinematic-slam-massive.wav"},  {"busted", "assets/sfx/cinematic-metal-big.wav"}};
  for (const auto& e : sfx) LoadOneShot(e[0], e[1]);

  // ---- voice lines (Windows TTS)
  const char* const voices[] = {
      "m1_a0", "m1_a1", "m1_a2", "m1_a3", "m1_a4", "m1_a5", "m1_a6", "m1_a7", "m1_a8", "m1_a9", "m1_a10",
      "m1_b0", "m1_b1", "m1_b2", "m1_b3", "m1_b4", "m1_b5", "m1_b6", "m1_b7", "m1_b8", "m1_b9", "m1_s0",
      "m1_s1", "m1_s2", "m1_s3", "m1_s4", "m1_s5", "m1_s6", "m1_w0", "m1_w1", "m1_w2", "m1_w3", "m1_w4",
      "m1_w5", "m1_c0", "m1_c1", "m1_c2", "m1_c3", "m1_c4", "m1_c5", "m1_c6", "m1_c7", "m1_d0", "m1_d1",
      "m1_d2", "m1_d3", "m1_d4", "m1_d5", "m1_h0", "m1_h1", "m1_h2", "m1_h3", "gang_shout", "police_stop", "police_out", "police_arrest",
      "police_wasted"};
  for (const char* v : voices) {
    const std::string p = Resolve(std::string("assets/voice/") + v + ".wav");
    if (FileExists(p.c_str())) voice_[v] = LoadSound(p.c_str());
  }

  // ---- engine: stacked harmonics of 48 Hz over exactly one second so the loop is seamless
  engine_ = MakeSound(MakeWave(kRate, [](int i) {
    const float t = static_cast<float>(i) / kRate;
    float v = 0.0f;
    for (int k = 1; k <= 9; ++k) {
      const float amp = 1.0f / std::pow(static_cast<float>(k), 0.85f) * (k % 2 == 0 ? 1.25f : 1.0f);
      v += amp * std::sin(kTwoPi * 48.0f * static_cast<float>(k) * t + static_cast<float>(k) * 0.7f);
    }
    v += 0.35f * std::sin(kTwoPi * 24.0f * t);                        // sub rumble
    v *= 0.78f + 0.22f * std::sin(kTwoPi * 12.0f * t);               // firing pulse
    return v * 0.26f;
  }));
  for (auto& a : engineAlias_) a = LoadSoundAlias(engine_);

  // ---- siren: triangle sweep 650 <-> 1500 Hz, 3 s; mean frequency * 3 s is a whole number of cycles
  siren_ = MakeSound(MakeWave(kRate * 3, [phase = 0.0f](int i) mutable {
    const float t = static_cast<float>(i) / (kRate * 3.0f);
    const float tri = t < 0.5f ? t * 2.0f : (1.0f - t) * 2.0f;
    const float f = 650.0f + 850.0f * tri;
    phase += kTwoPi * f / kRate;
    return 0.34f * (std::sin(phase) + 0.35f * std::sin(2.0f * phase) + 0.15f * std::sin(3.0f * phase));
  }));
  for (auto& a : sirenAlias_) a = LoadSoundAlias(siren_);

  // ---- horn: two notes, a minor third apart, with a hard attack
  horn_ = MakeSound(MakeWave(static_cast<int>(kRate * 0.7f), [](int i) {
    const float t = static_cast<float>(i) / kRate;
    const float env = std::min(1.0f, t * 60.0f) * std::clamp((0.7f - t) * 14.0f, 0.0f, 1.0f);
    auto saw = [&](float f) { return 2.0f * (std::fmod(t * f, 1.0f) - 0.5f); };
    return env * 0.30f * (saw(392.0f) + saw(494.0f) + 0.4f * std::sin(kTwoPi * 392.0f * t));
  }));

  // ---- tyre screech: band-limited noise
  screech_ = MakeSound(MakeWave(kRate, [lp1 = 0.0f, lp2 = 0.0f](int i) mutable {
    const float n = Noise();
    lp1 += 0.33f * (n - lp1);
    lp2 += 0.05f * (n - lp2);
    const float band = lp1 - lp2;  // roughly 0.4 - 3 kHz
    const float t = static_cast<float>(i) / kRate;
    const float edge = std::min({1.0f, t * 40.0f, (1.0f - t) * 40.0f});
    return band * 1.8f * edge * (0.8f + 0.2f * std::sin(kTwoPi * 7.0f * t));
  }));

  // ---- wind bed
  wind_ = MakeSound(MakeWave(kRate * 4, [lp = 0.0f](int i) mutable {
    const float t = static_cast<float>(i) / (kRate * 4.0f);
    lp += 0.012f * (Noise() - lp);
    const float edge = std::min({1.0f, t * 30.0f, (1.0f - t) * 30.0f});
    return lp * 5.5f * edge * (0.65f + 0.35f * std::sin(kTwoPi * 2.0f * t));
  }));

  // ---- footsteps: three short low-passed thumps with a dry scuff
  for (int v = 0; v < 3; ++v) {
    steps_[v] = MakeSound(MakeWave(static_cast<int>(kRate * 0.14f), [v, lp = 0.0f](int i) mutable {
      const float t = static_cast<float>(i) / kRate;
      lp += (0.25f - 0.04f * v) * (Noise() - lp);
      const float thump = std::sin(kTwoPi * (88.0f + 16.0f * v) * t) * std::exp(-t * 45.0f);
      return (lp * 1.6f * std::exp(-t * 38.0f) + thump * 0.8f) * 0.7f;
    }));
  }
  ready_ = true;
  return true;
}

void AudioSystem::Shutdown() {
  if (!ready_) return;
  StopSound(engine_);
  for (auto& a : engineAlias_) UnloadSoundAlias(a);
  for (auto& a : sirenAlias_) UnloadSoundAlias(a);
  UnloadSound(engine_);
  UnloadSound(siren_);
  UnloadSound(horn_);
  UnloadSound(screech_);
  UnloadSound(wind_);
  for (auto& s : steps_) UnloadSound(s);
  for (auto& [k, s] : oneShots_) UnloadSound(s);
  for (auto& [k, s] : voice_) UnloadSound(s);
  oneShots_.clear();
  voice_.clear();
  CloseAudioDevice();
  ready_ = false;
}

void AudioSystem::Play(const std::string& key, float volume, float pitch) {
  auto it = oneShots_.find(key);
  if (it == oneShots_.end()) return;
  SetSoundVolume(it->second, volume);
  SetSoundPitch(it->second, pitch);
  PlaySound(it->second);
}

void AudioSystem::KeepLooping(Sound& s, float volume, float pitch, float pan) {
  if (volume < 0.01f) {
    if (IsSoundPlaying(s)) StopSound(s);
    return;
  }
  SetSoundVolume(s, std::min(volume, 1.0f));
  SetSoundPitch(s, pitch);
  SetSoundPan(s, pan);
  if (!IsSoundPlaying(s)) PlaySound(s);
}

void AudioSystem::Update(DemoWorld& world, const Camera3D& cam, float dtSec) {
  (void)dtSec;
  if (!ready_) return;

  // ---- one-shot events from the simulation
  for (const AudioEvent& e : world.TakeAudioEvents()) {
    switch (e.kind) {
      case SfxKind::Horn:
        SetSoundVolume(horn_, 0.8f);
        PlaySound(horn_);
        break;
      case SfxKind::Crash:
        Play(e.intensity > 0.6f ? "crash_hard" : "crash_med", 0.45f + 0.55f * e.intensity, 0.9f + 0.2f * (1.0f - e.intensity));
        break;
      case SfxKind::PedHit: Play("ped_hit", 0.9f); Play("bump", 0.6f, 0.7f); break;
      case SfxKind::Chime: Play("chime", 0.45f * e.intensity); break;
      case SfxKind::KeyPickup: Play("keys", 0.9f); Play("chime", 0.4f); break;
      case SfxKind::PackagePickup: Play("latch_heavy", 0.9f); break;
      case SfxKind::PhoneRing: Play("phone", 0.9f); break;
      case SfxKind::Money: Play("money", 0.9f); break;
      case SfxKind::Wasted: Play("wasted", 1.0f); break;
      case SfxKind::Busted: Play("busted", 1.0f); break;
      case SfxKind::WantedUp: Play("alert", 0.8f); break;
      case SfxKind::WantedClear: Play("clear", 0.7f); break;
      case SfxKind::CarDoor: Play("door", 0.8f); break;
      case SfxKind::Voice: {
        auto it = voice_.find(e.id);
        if (it == voice_.end()) break;
        auto cur = voice_.find(currentVoice_);
        if (cur != voice_.end() && IsSoundPlaying(cur->second)) StopSound(cur->second);
        currentVoice_ = e.id;
        SetSoundVolume(it->second, 1.0f);
        PlaySound(it->second);
        break;
      }
    }
  }

  const Vec3 cp{cam.position.x, cam.position.y, cam.position.z};
  const bool driving = world.DrivingVehicleHandle() >= 0;
  const JoltVehicle* drv = world.GetDrivenVehicle();

  // ---- your engine + tyres
  if (drv) {
    const auto pose = drv->GetPose();
    const float speed = pose.speedMps;
    const float pitch = std::clamp(0.62f + speed * 0.055f, 0.62f, 2.7f);
    const float vol = std::clamp(0.28f + speed * 0.012f, 0.28f, 0.62f);
    KeepLooping(engine_, vol, pitch, 0.5f);
    const float ch = std::cos(pose.headingRad), sh = std::sin(pose.headingRad);
    const float lateral = std::abs(pose.vel.x * -ch + pose.vel.z * sh);
    const float slip = std::clamp((lateral - 3.0f) / 7.0f, 0.0f, 1.0f);
    KeepLooping(screech_, slip * (speed > 4.0f ? 0.55f : 0.0f), 0.95f + 0.1f * slip, 0.5f);
  } else {
    KeepLooping(engine_, 0.0f, 1.0f, 0.5f);
    KeepLooping(screech_, 0.0f, 1.0f, 0.5f);
  }
  wasDriving_ = driving;

  // ---- other moving engines (gang + police) and sirens, positioned relative to the camera
  struct Src {
    const ActiveVehicleEntry* e;
    float d;
  };
  std::vector<Src> srcs;
  for (const auto& e : world.Vehicles()) {
    if (!e.gang && !e.police) continue;
    srcs.push_back({&e, DistXZ(e.physics->GetPose().pos, cp)});
  }
  std::sort(srcs.begin(), srcs.end(), [](const Src& a, const Src& b) { return a.d < b.d; });
  int sirenIdx = 0;
  for (int i = 0; i < 3; ++i) {
    if (i < static_cast<int>(srcs.size())) {
      const auto pose = srcs[static_cast<size_t>(i)].e->physics->GetPose();
      const float d = srcs[static_cast<size_t>(i)].d;
      const float pan = 0.5f - 0.5f * RightAmount(cam, pose.pos.x, pose.pos.z);
      KeepLooping(engineAlias_[i], 0.55f * Falloff(d, 90.0f), std::clamp(0.6f + pose.speedMps * 0.05f, 0.6f, 2.4f), pan);
    } else {
      KeepLooping(engineAlias_[i], 0.0f, 1.0f, 0.5f);
    }
  }
  for (const auto& s : srcs) {
    if (!s.e->police || sirenIdx >= 2) continue;
    const auto pose = s.e->physics->GetPose();
    const float pan = 0.5f - 0.5f * RightAmount(cam, pose.pos.x, pose.pos.z);
    // a little doppler: higher while it closes in on you
    const float toward = ((cp.x - pose.pos.x) * pose.vel.x + (cp.z - pose.pos.z) * pose.vel.z) / std::max(1.0f, s.d);
    KeepLooping(sirenAlias_[sirenIdx], 0.9f * Falloff(s.d, 220.0f), 1.0f + std::clamp(toward * 0.004f, -0.06f, 0.06f), pan);
    ++sirenIdx;
  }
  for (; sirenIdx < 2; ++sirenIdx) KeepLooping(sirenAlias_[sirenIdx], 0.0f, 1.0f, 0.5f);

  // ---- footsteps (on foot) + wind
  if (!driving && world.PlayerSpeedMps() > 0.6f) {
    const float phase = world.PlayerStridePhase();
    const bool crossed = (lastStridePhase_ < 0.5f && phase >= 0.5f) || (lastStridePhase_ > phase + 0.3f);
    if (crossed) {
      stepIdx_ = (stepIdx_ + 1) % 3;
      SetSoundVolume(steps_[stepIdx_], std::clamp(0.3f + world.PlayerSpeedMps() * 0.06f, 0.3f, 0.85f));
      SetSoundPitch(steps_[stepIdx_], 0.92f + 0.05f * static_cast<float>(stepIdx_));
      PlaySound(steps_[stepIdx_]);
    }
    lastStridePhase_ = phase;
  } else {
    lastStridePhase_ = 0.0f;
  }
  KeepLooping(wind_, 0.10f, 1.0f, 0.5f);
}

}  // namespace pf
