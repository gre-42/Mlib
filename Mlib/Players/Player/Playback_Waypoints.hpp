#pragma once
#include <list>
#include <string>

namespace Mlib {

class GeographicMapping;
struct TrackElement;
class Player;

class PlaybackWaypoints{
public:
    explicit PlaybackWaypoints(Player& player);
    ~PlaybackWaypoints();
    bool has_waypoints() const;
    void select_next_waypoint();
    void set_waypoints(
        const GeographicMapping& geographic_mapping,
        const std::string& playback_filename,
        float speedup);
private:
    Player& player_;
    std::list<TrackElement> track_;
    std::list<TrackElement>::const_iterator current_track_element_;
    float speedup_;
};

}
