#pragma once
#include "gameplay/demo_world.hpp"
#include <raylib.h>
#include <string>
#include <unordered_map>
#include <vector>

namespace pf {

// All the game's sound: CC0 effects from sfx-kit (assets/sfx), Windows text-to-speech voice lines
// (assets/voice, made by tools/gen_voice.ps1) and sounds synthesised at start-up (engine, siren, horn,
// tyre screech, footsteps, wind). Driven entirely by DemoWorld state + its audio event queue.
class AudioSystem {
 public:
  ~AudioSystem();

  bool Init();
  void Shutdown();
  void Update(DemoWorld& world, const Camera3D& cam, float dtSec);
  bool Ready() const { return ready_; }

 private:
  struct Loop {
    Sound snd{};
    bool loaded = false;
  };

  Sound MakeSound(const Wave& w) const;
  void LoadOneShot(const std::string& key, const std::string& path);
  void Play(const std::string& key, float volume = 1.0f, float pitch = 1.0f);
  void KeepLooping(Sound& s, float volume, float pitch, float pan);

  bool ready_ = false;
  std::unordered_map<std::string, Sound> oneShots_;
  std::unordered_map<std::string, Sound> voice_;
  std::string currentVoice_;

  Sound engine_{}, engineAlias_[3]{}, siren_{}, sirenAlias_[2]{}, screech_{}, wind_{}, horn_{};
  Sound steps_[3]{};
  float lastStridePhase_ = 0.0f;
  int stepIdx_ = 0;
  bool wasDriving_ = false;
};

}  // namespace pf
