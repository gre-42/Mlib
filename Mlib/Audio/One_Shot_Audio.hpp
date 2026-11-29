#pragma once
#include <Mlib/Audio/Audio_Entity_State.hpp>
#include <Mlib/Audio/Audio_Source.hpp>
#include <Mlib/Math/Fixed_Point_Number.hpp>
#include <Mlib/Memory/Dangling_Base_Class.hpp>
#include <Mlib/Memory/Event_Emitter.hpp>
#include <Mlib/Os/Threads/Fast_Mutex.hpp>
#include <Mlib/Physics/Interfaces/IAdvance_Time.hpp>
#include <Mlib/Scene_Config/Scene_Precision.hpp>
#include <functional>
#include <list>
#include <memory>

namespace Mlib {

template <class... Args>
class EventReceiverDeletionToken;
class AudioBuffer;
#ifndef USE_PCM_FILTERS
class AudioLowpass;
#endif
template <class T>
struct Interval;
enum class AudioPeriodicity;

struct AudioSourceAndPosition {
    AudioSourceAndPosition(
        const AudioBuffer& buffer,
        PositionRequirement position_requirement,
        float alpha,
        const AudioSourceState<ScenePos>& position);
    ~AudioSourceAndPosition();
    AudioSource source;
    AudioSourceState<ScenePos> position;
};

class OneShotAudio final: public IAdvanceTime, public virtual DanglingBaseClass {
    OneShotAudio(const OneShotAudio&) = delete;
    OneShotAudio &operator=(const OneShotAudio&) = delete;
public:
    explicit OneShotAudio(
        PositionRequirement position_requirement,
        std::function<bool()> paused,
        EventEmitter<>& paused_changed);
    ~OneShotAudio();
    void advance_time();
    virtual void advance_time(float dt, const StaticWorld& world) override;
    std::shared_ptr<AudioSourceAndPosition> play(
        const AudioBuffer& audio_buffer,
#ifndef USE_PCM_FILTERS
        const AudioLowpass* lowpass,
#endif
        const AudioSourceState<ScenePos>& position,
        AudioPeriodicity periodicity,
        const std::optional<Interval<float>>& distance_clamping,
        float gain,
        float alpha = NAN);
    void stop();
private:
    PositionRequirement position_requirement_;
    std::list<std::shared_ptr<AudioSourceAndPosition>> sources_;
    mutable FastMutex mutex_;
    std::function<bool()> paused_;
    EventReceiverDeletionToken<> erdt_;
};

}
