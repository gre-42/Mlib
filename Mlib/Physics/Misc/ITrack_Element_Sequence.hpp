#pragma once
#include <cstddef>
#include <optional>

namespace Mlib {

class GeographicMapping;
struct TrackElementExtended;

class ITrackElementSequence {
public:
    virtual ~ITrackElementSequence() = default;
    virtual TrackElementExtended read(
        const std::optional<TrackElementExtended>& predecessor,
        const GeographicMapping& inverse_geographic_mapping,
        size_t ntransformations) = 0;
    virtual bool eof() const = 0;
    virtual void restart() = 0;
};

}
