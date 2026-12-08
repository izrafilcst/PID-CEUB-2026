#pragma once

/** Optical estimate in the robot frame. */
struct TrackReading {
    float errorMm;    ///< Offset from the robot center, positive to the right.
    float confidence; ///< Quality of the position estimate, from 0 to 1.
    bool lineValid;   ///< A plausible main line was observed in this sample.
    bool crossing;    ///< A contiguous bright region suggests a crossing.
    bool rightMark;   ///< A separated right-hand group is a mark candidate.
};

/** Extracts the main line and track context from one QTR-8A scan at a time. */
class TrackObservation {
public:
    /** offsetMm is the position of the sensor bar midpoint, positive to the right. */
    explicit TrackObservation(float offsetMm);

    /** Clears the position and mark history. */
    void reset();

    /**
     * Reads eight normalized channels (0–1000, white high). When inverted, input index 0
     * is the rightmost sensor. Invalid observations return the last valid error.
     */
    TrackReading update(const int* normalized, bool inverted = false);

private:
    float _offsetMm;
    float _lastLineMm = 0.0f;
    bool _hasLine = false;
    bool _previousLineSupported = false;
};
