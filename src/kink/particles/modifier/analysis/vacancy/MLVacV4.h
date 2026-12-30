#pragma once

#include <kink/particles/Particles.h>
#include <kink/stdobj/simcell/SimulationCell.h>

namespace Kink {

struct MLVacV4View {
    enum Layer
    {
        Reciprocal = 1,
        Missing = 2,
        Assignment = 4
    };
    int layers;
    int focus;
    Particles* overlay;
    bool keepAtoms;
};

struct MLVacV4Result {
    Vector3 scale;  // Per-axis map from input to the lattice-rescaled frame.
    std::vector<int32_t> contested;
    qint64 sites = 0, extra = 0, balance = 0, dropped = 0, recombined = 0;
    bool certain = false;
    int focus = 0;
    int reciprocal = 0, predicted = 0, assigned = 0;
    QStringList warnings;
    // Absence of a comparison is different from two empty sets agreeing.
    qint64 delaunay = -1, matched = -1;
    bool verified = false;
    QString checkError;
};

MLVacV4Result runMLVacV4(const BufferReadAccess<Point3>& positions, const SimulationCellData& cell, FloatType a0, bool bcc, bool verify,
                         std::vector<Point3>& vacancies, const MLVacV4View& view, TaskProgress& progress);

}  // namespace Kink
