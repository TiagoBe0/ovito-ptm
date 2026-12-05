////////////////////////////////////////////////////////////////////////////////////////
//
//  Copyright 2026 OVITO GmbH, Germany
//
//  This file is part of OVITO (Open Visualization Tool).
//
//  OVITO is free software; you can redistribute it and/or modify it either under the
//  terms of the GNU General Public License version 3 as published by the Free Software
//  Foundation (the "GPL") or, at your option, under the terms of the MIT License.
//  If you do not alter this notice, a recipient may use your version of this
//  file under either the GPL or the MIT License.
//
//  You should have received a copy of the GPL along with this program in a
//  file LICENSE.GPL.txt.  You should have received a copy of the MIT License along
//  with this program in a file LICENSE.MIT.txt
//
//  This software is distributed on an "AS IS" basis, WITHOUT WARRANTY OF ANY KIND,
//  either express or implied. See the GPL or the MIT License for the specific language
//  governing rights and limitations.
//
////////////////////////////////////////////////////////////////////////////////////////

#pragma once


#include <ovito/crystalanalysis/CrystalAnalysis.h>
#include <ovito/crystalanalysis/objects/DislocationNetwork.h>
#include <ovito/stdobj/simcell/SimulationCell.h>
#include <ovito/stdobj/lines/Lines.h>
#include <ovito/stdobj/lines/LinesVis.h>
#include <ovito/core/dataset/pipeline/Modifier.h>
#include <ovito/core/dataset/pipeline/ModificationNode.h>

namespace Ovito {

/**
 * \brief Tracks the identity of dislocation lines across the frames of a trajectory.
 *
 * The modifier expects an upstream DislocationNetwork (produced e.g. by the Dislocation analysis
 * modifier) for every frame. It scans the whole trajectory once, matches dislocation segments
 * between frames using a multi-scale ("telescopic") coarse-to-fine scheme, and assigns a
 * persistent track ID to each segment. The track ID is stored in DislocationSegment::trackId and
 * can be used to color each dislocation with a stable color throughout the animation.
 */
class OVITO_CRYSTALANALYSIS_EXPORT DislocationTrackingModifier : public Modifier
{
    /// Give this modifier class its own metaclass.
    class DislocationTrackingModifierClass : public ModifierClass
    {
    public:

        /// Inherit constructor from base class.
        using ModifierClass::ModifierClass;

        /// Asks the metaclass whether the modifier can be applied to the given input data.
        virtual bool isApplicableTo(const DataCollection& input) const override;
    };

    OVITO_CLASS_META(DislocationTrackingModifier, DislocationTrackingModifierClass)

public:

    /// Constructor: creates the visual element for the trajectory trails.
    void initializeObject(ObjectInitializationFlags flags);

    /// Replaces a visual element owned by this modifier (trajectory trails).
    virtual void replaceVisualElement(DataVis* visElement, const std::function<OORef<DataVis>(const QString&)>& getReplacement) override;

    /// Is called by the pipeline system before a new modifier evaluation begins.
    virtual void preevaluateModifier(const ModifierEvaluationRequest& request, PipelineEvaluationResult::EvaluationTypes& evaluationTypes, TimeInterval& validityInterval) const override;

    /// Modifies the input data.
    virtual Future<PipelineFlowState> evaluateModifier(const ModifierEvaluationRequest& request, PipelineFlowState&& state) override;

    /// Refresh the viewports and data inspector after the (asynchronous) trajectory scan completes,
    /// so the newly computed track colors and metric attributes become visible without user interaction.
    virtual bool shouldRefreshViewportsAfterEvaluation() override { return true; }

private:

    /// Maximum distance (in simulation units) between the centroids of two segments in
    /// consecutive frames for them to be considered the same dislocation. A value <= 0 means
    /// the threshold is determined automatically from the simulation cell size.
    DECLARE_MODIFIABLE_PROPERTY_FIELD(FloatType{0}, maxMatchingDistance, setMaxMatchingDistance);

    /// Relative tolerance for comparing the (spatial) Burgers vectors of two candidate segments.
    DECLARE_MODIFIABLE_PROPERTY_FIELD(FloatType{0.25}, burgersTolerance, setBurgersTolerance);

    /// Maximum number of consecutive frames a dislocation may be missing from the DXA output and
    /// still have its track bridged across the gap (the "telescopic" coarse scale). 0 disables bridging.
    DECLARE_MODIFIABLE_PROPERTY_FIELD(int{2}, maxBridgeGap, setMaxBridgeGap);

    /// Minimum number of frames a track must span to be kept and colored. Shorter (noise) tracks
    /// keep trackId = -1.
    DECLARE_MODIFIABLE_PROPERTY_FIELD(int{1}, minTrackLength, setMinTrackLength);

    /// Controls whether each segment is assigned a stable per-track color.
    DECLARE_MODIFIABLE_PROPERTY_FIELD(bool{true}, colorByTrack, setColorByTrack);

    /// Physical time between two consecutive trajectory frames, used to convert per-dislocation
    /// displacements into velocities. The reported velocity is in (length unit) / (this unit).
    DECLARE_MODIFIABLE_PROPERTY_FIELD(FloatType{1}, timePerFrame, setTimePerFrame);

    /// Draw the trajectory trail (centroid path) of each dislocation track up to the current frame.
    DECLARE_MODIFIABLE_PROPERTY_FIELD(bool{true}, showTrails, setShowTrails);

    /// Number of past frames to include in each trail (0 = full history).
    DECLARE_MODIFIABLE_PROPERTY_FIELD(int{0}, trailLength, setTrailLength);

    /// The visual element used to render the dislocation trajectory trails.
    DECLARE_MODIFIABLE_REFERENCE_FIELD_FLAGS(OORef<LinesVis>, trailsVis, setTrailsVis, PROPERTY_FIELD_DONT_PROPAGATE_MESSAGES | PROPERTY_FIELD_MEMORIZE | PROPERTY_FIELD_OPEN_SUBEDITOR);

    // ---- Diagnostic switches -------------------------------------------------------------------
    // These turn off individual ingredients of the matching and velocity algorithms so that each
    // one's contribution can be measured against a known ground truth (ablation study). They are
    // deliberately kept out of the GUI panel: every one of them makes the tracker worse, and they
    // exist only to quantify by how much. All default to the full algorithm.

    /// Measure the matching distance in 3D instead of projecting it perpendicular to the line.
    DECLARE_MODIFIABLE_PROPERTY_FIELD(bool{true}, projectPerpendicular, setProjectPerpendicular);

    /// Accept a Burgers vector match in the spatial frame, not only in the crystal frame.
    DECLARE_MODIFIABLE_PROPERTY_FIELD(bool{true}, matchSpatialBurgers, setMatchSpatialBurgers);

    /// Exempt lines that close through the periodic boundary from the along-line displacement gate.
    DECLARE_MODIFIABLE_PROPERTY_FIELD(bool{true}, pbcClosedExemption, setPbcClosedExemption);

    /// Report the time-averaged drift as the velocity; otherwise the mean frame-to-frame displacement.
    DECLARE_MODIFIABLE_PROPERTY_FIELD(bool{true}, driftVelocity, setDriftVelocity);
};

/**
 * Stores the precomputed trajectory-wide dislocation tracking information for one application of
 * the DislocationTrackingModifier in a pipeline.
 */
class OVITO_CRYSTALANALYSIS_EXPORT DislocationTrackingModificationNode : public ModificationNode
{
    OVITO_CLASS(DislocationTrackingModificationNode)

public:

    /// Compact per-segment descriptor used for matching.
    struct SegmentDescriptor {
        Point3 centroid = Point3::Origin();
        Vector3 burgersSpatial = Vector3::Zero();  ///< Burgers vector in the lab frame.
        Vector3 burgersLocal = Vector3::Zero();    ///< Burgers vector in the crystal frame (stable under lattice rotation; used for matching).
        Vector3 lineDir = Vector3::Zero();         ///< Unit line direction (end-to-end); drift is projected perpendicular to it (glide velocity).
        FloatType length = 0;
        bool pbcClosed = false;                    ///< The line closes on itself through the periodic boundary.
        int structure = -1;
        int typeId = -1;   ///< Index into _typeNames (Burgers vector family), or -1 if unknown.
    };

    /// Aggregated dislocation metrics computed for a single trajectory frame.
    struct FrameMetrics {
        int trackCount = 0;            ///< Number of distinct tracks present in this frame.
        int births = 0;                ///< Tracks that start in this frame (nucleation + junction splits).
        int deaths = 0;                ///< Tracks that end in this frame (annihilation + junction merges).
        int nucleation = 0;            ///< Births with no neighbouring dislocation: true nucleation.
        int annihilation = 0;          ///< Deaths with no surviving neighbour: true annihilation.
        int reactions = 0;             ///< Births/deaths next to another dislocation: junction splits/merges.
        FloatType totalDensity = 0;    ///< Total dislocation density (line length / cell volume).
        int measuredVelocityCount = 0;
        FloatType meanVelocity = std::numeric_limits<FloatType>::quiet_NaN();    ///< Mean per-dislocation speed in this frame.
        FloatType medianVelocity = std::numeric_limits<FloatType>::quiet_NaN();  ///< Median per-dislocation speed in this frame.
        FloatType maxVelocity = std::numeric_limits<FloatType>::quiet_NaN();     ///< Maximum per-dislocation speed in this frame.
        std::vector<FloatType> densityByType;  ///< Density per Burgers vector family (indexed like _typeNames).
    };

    /// Whole-trajectory summary of a single track, i.e. of one physical dislocation followed over time.
    struct TrackSummary {
        int firstFrame = -1;         ///< First frame in which the track appears.
        int lastFrame = -1;          ///< Last frame in which the track appears.
        int numAppearances = 0;      ///< Number of frames in which the dislocation was actually detected.
        int typeId = -1;             ///< Burgers vector family (index into _typeNames) of the longest appearance.
        FloatType meanLength = 0;    ///< Mean line length over the track's lifetime.
        FloatType velocity = -1;     ///< Glide drift speed, or -1 if the track is too short-lived to fit one.
    };

    /// Centroid of a dislocation line: midpoints of its consecutive spans weighted by span length.
    /// Unlike the mean of the sampling points, it does not depend on where DXA opens a periodic
    /// line or on how densely it samples each span. Falls back to the point mean for a zero-length line.
    static Point3 lineCentroid(const std::deque<Point3>& line);

    /// Returns true if the trajectory has already been scanned and tracks have been assigned.
    bool tracksReady() const { return _tracksComputed; }

    /// Returns the number of distinct tracks found in the trajectory (after the length filter).
    int numTracks() const { return _numTracks; }

    /// Returns or creates a dense type ID for the given Burgers vector family name.
    int typeIdForName(const QString& name);

    /// Returns the names of the Burgers vector families encountered (indexed by dense type ID).
    const std::vector<QString>& typeNames() const { return _typeNames; }

    /// Returns the whole-trajectory summary of every track found (indexed by track ID).
    const std::vector<TrackSummary>& trackSummaries() const { return _trackSummaries; }

    /// Returns the measured glide drift speed of the given track, or -1 if it was not measured
    /// (unknown track, or a track too short-lived for a meaningful drift fit).
    FloatType velocityOfTrack(int trackId) const {
        if(trackId < 0 || trackId >= (int)_trackSummaries.size()) return FloatType(-1);
        return _trackSummaries[trackId].velocity;
    }

    /// Returns the persistent track ID for the given segment of the given frame, or -1 if none.
    int trackIdOf(int frame, int segmentIndex) const {
        if(frame < 0 || frame >= (int)_trackIds.size()) return -1;
        const auto& frameTracks = _trackIds[frame];
        if(segmentIndex < 0 || segmentIndex >= (int)frameTracks.size()) return -1;
        return frameTracks[segmentIndex];
    }

    /// Scans the whole trajectory (if not already done) and assigns persistent track IDs.
    SharedFuture<void> computeTracks(const ModifierEvaluationRequest& request);

    /// Writes the precomputed track IDs (and optional colors) into the dislocation network of the current frame.
    void applyTracks(const ModifierEvaluationRequest& request, PipelineFlowState& state);

protected:

    /// Sends an event to all dependents of this RefTarget.
    virtual void notifyDependentsImpl(const ReferenceEvent& event) noexcept override;

    /// Rescales the times of all animation keys from the old animation interval to the new interval.
    virtual void rescaleTime(const TimeInterval& oldAnimationInterval, const TimeInterval& newAnimationInterval) override;

    /// Throws away all precomputed tracking information.
    void invalidateTrackData();

    /// Runs the multi-scale matching over the collected descriptors and fills the track table.
    void buildTracks();

private:

    /// Background task that scans the trajectory; kept to deduplicate concurrent requests.
    WeakSharedFuture<void> _trackingWeakFuture;

    /// True once _trackIds has been filled.
    bool _tracksComputed = false;

    /// Number of distinct tracks (after length filtering).
    int _numTracks = 0;

    /// Per-frame, per-segment descriptors collected while scanning the trajectory. [frame][segmentIndex]
    std::vector<std::vector<SegmentDescriptor>> _frameDescriptors;

    /// Per-frame minimum-image helper for each scanned frame. [frame]
    std::vector<DataOORef<const SimulationCell>> _frameCells;

    /// Per-frame, per-segment persistent track IDs. [frame][segmentIndex]
    std::vector<std::vector<int>> _trackIds;

    /// Names of the Burgers vector families encountered (dense type IDs index into this).
    std::vector<QString> _typeNames;

    /// Aggregated metrics for each scanned frame. [frame]
    std::vector<FrameMetrics> _frameMetrics;

    /// Whole-trajectory summary of each track, including its drift velocity. [trackId]
    std::vector<TrackSummary> _trackSummaries;

    /// Working object that collects descriptors for each scanned frame.
    struct FrameCollector {
        DislocationTrackingModificationNode* _node;
        std::unique_ptr<TaskProgress> _progress;

        /// Extracts the descriptors of all segments of one trajectory frame.
        void operator()(int frame, const PipelineFlowState& state);
    };
};

}   // End of namespace
