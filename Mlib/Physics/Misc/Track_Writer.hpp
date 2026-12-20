#pragma once
#include <iosfwd>
#include <memory>
#include <string>

namespace Mlib {

struct TrackElement;
template <class TDir, class TPos, size_t n>
class TransformationMatrix;
class GeographicMapping;

class TrackWriter {
public:
    TrackWriter(
        const std::string& filename,
        const GeographicMapping* geographic_mapping);
    ~TrackWriter();
    void write(const TrackElement& e);
    void flush();
private:
    std::string filename_;
    const GeographicMapping* geographic_mapping_;
    std::unique_ptr<std::ostream> ofstr_;
};

}
