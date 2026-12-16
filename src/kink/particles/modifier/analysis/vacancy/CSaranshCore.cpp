////////////////////////////////////////////////////////////////////////////////////////
//
//  Port of the defect detection of CSaransh (https://github.com/haptork/csaransh), csaransh_pp at
//  commit 3480ae8 (release 0.4 plus 10 commits). Copyright the authors of CSaransh: Utkarsh
//  Bhardwaj, Harsh Hemani, Manoj Warrier, Nancy Semwal, Kawsar Ali, Ashok Arya (Bhabha Atomic
//  Research Centre), as listed in J. Open Source Softw. 4(34), 1461 (2019), doi:10.21105/joss.01461;
//  the CSaransh sources carry no copyright line of their own. Translated to Kink and modified
//  (cancellation points and memory limits, see below) by the Kink contributors, December 2026.
//
//  This file is derived from CSaransh, which is licensed under the GNU General Public License
//  version 3. Unlike the rest of Kink, this file is therefore available ONLY under the terms of
//  the GPL version 3 (see LICENSE.GPL.txt), not under the MIT license.
//
//  This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY;
//  without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
//
////////////////////////////////////////////////////////////////////////////////////////

#include "CSaranshCore.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <set>
#include <utility>

// Each function names its counterpart in csaransh-pp. The arithmetic keeps the original types: csaransh-pp calls the
// global fabs(double) on long double values and floorf(float) on the rounded site coordinates, which is reproduced with
// explicit casts so that the results do not depend on which overloads the headers of this translation unit expose.

namespace Kink::CSaransh {

namespace {

constexpr double epsilon = 1e-6;            // csaransh::invars::epsilon
constexpr int minClusterPoints = 6;         // csaransh::invars::minClusterPoints
constexpr int minClusterSize = 2;           // csaransh::invars::minClusterSize
constexpr size_t cancelInterval = 4096;     // Iterations between calls of Config::checkCanceled.

/// The limits of the port that do not depend on the safe-run checks (see CSaranshCore.h).
size_t maxVacancies(size_t nAtoms) { return std::max<size_t>(1000, nAtoms / 10); }
size_t maxDefects(size_t nAtoms) { return std::max<size_t>(2000, nAtoms / 5); }

void checkCanceled(const Config& config, size_t iteration)
{
    if(config.checkCanceled && iteration % cancelInterval == 0)
        config.checkCanceled();
}

using OffsetCoords = std::tuple<Coords, double, Coords>;    // closest site (units of a0), offset, coordinates

/// csaransh::AddOffset for the bcc lattice: closest lattice site of an atom and its distance.
class AddOffset
{
public:
    AddOffset(double latConst, const Coords& origin) : _origin{{origin[0], origin[1], origin[2]}}, _latConst(latConst) {
        _sites.push_back({{0.0, 0.0, 0.0}});
        _sites.push_back({{0.5, 0.5, 0.5}});
        for(auto& site : _sites)
            for(auto& x : site)
                x *= _latConst;
    }

    OffsetCoords operator()(const Coords& c) const {
        std::array<long double, 3> coords{{c[0], c[1], c[2]}};
        std::array<long double, 3> modCoords;
        std::array<long double, 3> divCoords;
        Coords cellPos;
        for(int i = 0; i < 3; i++) {
            long double orig = coords[i] - (_origin[i] * _latConst);
            modCoords[i] = std::fmod(orig, _latConst);
            divCoords[i] = int(orig / _latConst);
        }
        double min = -1.;
        std::array<int, 3> mirror;
        for(const auto& it : _sites) {
            double temp = calcDistMirror(it, modCoords, _latConst, mirror);
            if(temp < min || min == -1) {
                min = temp;
                for(int i = 0; i < 3; i++) {
                    cellPos[i] = static_cast<double>((divCoords[i] + mirror[i] + it[i] / _latConst) + _origin[i]);
                    const float scaled = static_cast<float>(cellPos[i] * roundOffTo);
                    cellPos[i] = static_cast<double>(static_cast<long double>(std::floor(scaled)) / roundOffTo);
                }
            }
        }
        return std::make_tuple(cellPos, min, c);
    }

private:
    /// Shorter of the direct and the periodic-image distance within one unit cell (_calcDistMirror).
    static double calcDistMirror(const std::array<long double, 3>& a, const std::array<long double, 3>& b, long double size, std::array<int, 3>& mirror) {
        long double res = 0;
        for(int i = 0; i < 3; i++) {
            long double dist = std::fabs(static_cast<double>(a[i] - b[i]));
            if(dist > size * 0.5) {
                dist = size - dist;
                mirror[i] = b[i] < 0 ? -1 : 1;
            }
            else {
                mirror[i] = 0;
            }
            res += dist * dist;
        }
        return static_cast<double>(std::sqrt(res));
    }

    std::vector<std::array<long double, 3>> _sites;
    std::array<long double, 3> _origin;
    long double _latConst;
    static constexpr long double roundOffTo = 10000.0;
};

/// csaransh::NextExpected: enumerates the bcc lattice sites in the order of the sorted atoms.
class NextExpected
{
public:
    NextExpected(Coords mn, Coords mx, Coords maxCur) : _min{mn}, _max{mx}, _minCur{mn}, _maxCur{maxCur}, _cur{mn} {}

    const Coords& minCur() const { return _minCur; }
    const Coords& maxCur() const { return _maxCur; }
    const Coords& cur() const { return _cur; }

    bool allMax() const {
        constexpr auto eps = 1e-4;
        for(size_t i = 0; i < _cur.size(); i++)
            if((_cur[i] + eps) < _max[i]) return false;
        return true;
    }

    const Coords& increment() {
        Coords& c = _cur;
        constexpr auto eps = 1e-4;
        for(auto i : {2, 1, 0}) {
            if(c[i] < (_maxCur[i] - eps)) {
                if(i > 0) {
                    c[i] += 1.0;
                }
                else {
                    c[i] += 0.5;
                    for(auto j = 0; j <= 2; ++j) {
                        if(std::fabs(_minCur[j] - _min[j]) < eps)
                            _minCur[j] = _minCur[j] + 0.5;
                        else
                            _minCur[j] = _minCur[j] - 0.5;
                        if(std::fabs(_maxCur[j] - _max[j]) < eps)
                            _maxCur[j] = _maxCur[j] - 0.5;
                        else
                            _maxCur[j] = _maxCur[j] + 0.5;
                    }
                }
                for(auto j = i + 1; j <= 2; ++j)
                    c[j] = _minCur[j];
                return c;
            }
        }
        bool flag = false;
        for(size_t i = 0; i < _max.size(); i++)
            if(_maxCur[i] != _max[i]) flag = true;
        if(flag) {
            for(size_t i = 0; i < _max.size(); i++) {
                _maxCur[i] = _max[i];
                _minCur[i] = _min[i] + 0.5;
            }
            c[0] = _maxCur[0];
            c[1] = _minCur[1];
            c[2] = _minCur[2];
        }
        return c;
    }

private:
    Coords _min, _max, _minCur, _maxCur;
    Coords _cur;
};

/// csaransh::UnionFind<2, DefectT>: union by weight keyed on the cluster id of the defects.
class UnionFind
{
public:
    DefectT operator[](const DefectT& obj) {
        int curId = std::get<2>(obj);
        if(parents.find(curId) == parents.end()) {
            parents[curId] = std::make_tuple(curId, obj);
            weights[curId] = 1;
            return obj;
        }
        return std::get<1>(parents[compress(curId)]);
    }

    template<class Pred> void uniteIf(const DefectT& obj, Pred&& pred) {
        std::vector<DefectT> vobj{obj};
        for(auto& it : parents) {
            auto& val = std::get<1>(it.second);
            if(pred(obj, val)) vobj.push_back(val);
        }
        unite(vobj);
    }

    std::vector<DefectT> getAll() {
        std::vector<DefectT> res;
        res.reserve(parents.size());
        for(auto it : parents) {
            auto val = std::get<1>(it.second);
            std::get<2>(val) = compress(std::get<0>(it.second));
            res.emplace_back(val);
        }
        return res;
    }

private:
    /// Root of an existing key, with path compression (operator[] / find of the original).
    int compress(int curId) {
        std::vector<int> path{curId};
        auto root = std::get<0>(parents[curId]);
        while(root != path[path.size() - 1]) {
            path.push_back(root);
            root = std::get<0>(parents[root]);
        }
        for(auto& it : path)
            std::get<0>(parents[it]) = root;
        return root;
    }

    void unite(const std::vector<DefectT>& lobj) {
        std::set<int> roots;
        for(const auto& it : lobj)
            roots.insert(std::get<2>((*this)[it]));
        std::vector<std::pair<int, int>> wTemp;
        for(int key : roots)
            wTemp.emplace_back(weights[key], key);
        auto heaviest = std::max_element(wTemp.begin(), wTemp.end())->second;
        for(auto& r : roots) {
            if(r != heaviest) {
                weights[heaviest] += weights[r];
                std::get<0>(parents[r]) = heaviest;
            }
        }
    }

    std::map<int, std::tuple<int, DefectT>> parents;
    std::map<int, int> weights;
};

/// Equality of lattice sites within 1e-2 (cmpApprox).
int cmpApprox(const Coords& c1, const Coords& c2)
{
    auto eps = 1e-2;
    for(auto i : {0, 1, 2})
        if(std::fabs(c1[i] - c2[i]) > eps) return (c1[i] > c2[i]) ? 1 : -1;
    return 0;
}

double calcDistSqr(const Coords& a, const Coords& b)
{
    double dist = 0.0;
    for(auto i : {0, 1, 2})
        dist += (a[i] - b[i]) * (a[i] - b[i]);
    return dist;
}

double calcDist(const Coords& a, const Coords& b)
{
    return std::sqrt(calcDistSqr(a, b));
}

/// Whether a lattice site is one of the (sorted) vacancy sites (existAnchorInter).
bool existAnchorInter(const Coords& t, const std::vector<std::tuple<Coords, bool>>& v)
{
    auto temp = std::make_tuple(t, false);
    auto it = std::lower_bound(v.begin(), v.end(), temp, [](const std::tuple<Coords, bool>& a, const std::tuple<Coords, bool>& b) {
        return cmpApprox(std::get<0>(a), std::get<0>(b)) < 0;
    });
    return it != v.end() && cmpApprox(std::get<0>(*it), t) == 0;
}

/// Marks a vacancy and its closest interstitial within a0 as not surviving (clean).
void clean(std::vector<std::tuple<Coords, Coords, bool>>& inter, std::vector<std::tuple<Coords, bool>>& vac, double latticeConst)
{
    const auto& thresh = latticeConst;
    for(size_t i = 0; i < vac.size(); ++i) {
        if(!std::get<1>(vac[i])) continue;
        auto min = thresh + 1e-6;
        size_t minj = 0;
        for(size_t j = 0; j < inter.size(); ++j) {
            if(!std::get<2>(inter[j])) continue;
            auto dist = calcDist(std::get<0>(vac[i]), std::get<1>(inter[j]));
            if(dist < min) {
                min = dist;
                minj = j;
            }
        }
        if(min < thresh) {
            std::get<1>(vac[i]) = false;
            std::get<2>(inter[minj]) = false;
        }
    }
}

/// Removes the median offset (at most a0/4 per atom) from the origin (correctOrigin).
Coords correctOrigin(const std::vector<Coords>& atoms, Coords origin, double latConst)
{
    std::vector<double> allOffsets(atoms.size());
    const int topOffsetsToIgnore = atoms.size() > 2000 ? 1000 : atoms.size() / 10;
    Coords res;
    for(int i = 0; i < 3; i++) {
        auto offsets = 0.0;
        for(size_t j = 0; j < atoms.size(); j++) {
            auto offset = std::fmod(atoms[j][i] - (origin[i] * latConst), latConst / 2.0);
            if(offset > latConst / 4.0) offset -= latConst / 2.0;
            allOffsets[j] = offset;
        }
        auto toConsider = allOffsets.size() - topOffsetsToIgnore;
        std::nth_element(allOffsets.begin(), allOffsets.begin() + toConsider, allOffsets.end(),
            [](double a, double b) { return std::fabs(a) < std::fabs(b); });
        for(size_t k = 0; k < toConsider; k++)
            offsets += allOffsets[k];
        res[i] = origin[i] + ((offsets / toConsider) / latConst);
    }
    return res;
}

/// Lattice origin from the atom with the smallest x+y+z (estimateOrigin).
Coords estimateOrigin(const std::vector<Coords>& atoms, double latConst)
{
    auto res = std::min_element(atoms.begin(), atoms.end(), [](const Coords& a, const Coords& b) {
        return (a[0] + a[1] + a[2]) < (b[0] + b[1] + b[2]);
    });
    auto originEstimated = *res;
    for(auto& x : originEstimated)
        x /= latConst;
    AddOffset obj2{latConst, originEstimated};
    return correctOrigin(atoms, std::get<0>(obj2(*res)), latConst);
}

Coords getInitialMax(const Coords& origin, const Coords& maxes)
{
    auto maxes1 = maxes;
    constexpr auto eps = 1e-2;
    for(auto i = 0; i < 3; i++) {
        if(maxes[i] - origin[i] - (int(maxes[i] - origin[i])) < eps)
            maxes1[i] = maxes[i];
        else
            maxes1[i] = maxes[i] - 0.5;
    }
    return maxes1;
}

/// The lattice walk (atoms2defects). Stores the defects before clustering in `defects` and returns the error status.
Error atoms2defects(std::vector<OffsetCoords>& atoms, double latConst, const Config& config, std::vector<DefectT>& defects, std::vector<std::string>& warnings)
{
    std::sort(atoms.begin(), atoms.end());
    const auto minmax = std::minmax_element(atoms.begin(), atoms.end(), [](const auto& ao, const auto& bo) {
        const auto& a = std::get<0>(ao);
        const auto& b = std::get<0>(bo);
        return (a[0] + a[1] + a[2]) < (b[0] + b[1] + b[2]);
    });
    auto firstRow = std::get<0>(*(minmax.first));
    auto lastRow = std::get<0>(*(minmax.second));
    auto maxes = lastRow;
    auto maxesInitial = getInitialMax(firstRow, maxes);
    NextExpected nextExpected{firstRow, maxes, maxesInitial};
    std::tuple<double, Coords, Coords> pre;
    bool isPre = false;
    const auto thresh = config.thresholdFactor * latConst;
    std::vector<std::tuple<double, Coords, Coords>> interThresh;
    std::vector<std::tuple<Coords, Coords, bool>> interstitials;
    std::vector<std::tuple<Coords, bool>> vacancies;
    std::vector<int> vacSias;
    std::vector<std::tuple<Coords, Coords, bool>> freeInterstitials;
    const auto boundaryThresh = config.ignoreBoundaryDefects ? 0.501 : 0.00;
    auto boundaryPred = [](const Coords& ar, const Coords& min, const Coords& max, double th) {
        for(size_t i = 0; i < ar.size(); i++)
            if(ar[i] - th < min[i] || ar[i] + th > max[i]) return true;
        return false;
    };
    const auto& extraFactor = config.extraDefectsSafetyFactor;
    size_t iteration = 0;
    for(const auto& row : atoms) {
        checkCanceled(config, ++iteration);
        Coords ar = std::get<0>(row);
        double curOffset = std::get<1>(row);
        Coords c = std::get<2>(row);
        const auto cmpRes = cmpApprox(ar, nextExpected.cur());
        if(nextExpected.allMax()) break;
        if(config.addThresholdDefects && curOffset > thresh)
            interThresh.emplace_back(curOffset, ar, c);
        if(cmpRes == 0) {   // atom at the expected lattice site
            nextExpected.increment();
            pre = std::make_tuple(curOffset, ar, c);
            isPre = true;
        }
        else if(cmpRes > 0) {   // sites skipped before this atom are vacancies
            while(cmpApprox(ar, nextExpected.cur()) > 0 && cmpApprox(nextExpected.cur(), lastRow) <= 0 && !nextExpected.allMax()) {
                if(!boundaryPred(nextExpected.cur(), nextExpected.minCur(), nextExpected.maxCur(), boundaryThresh)) {
                    vacSias.emplace_back(interstitials.size());
                    vacancies.emplace_back(nextExpected.cur(), true);
                    if(config.safeRunChecks && vacancies.size() * extraFactor > atoms.size())
                        return Error::VacOverflow;
                    if(vacancies.size() > maxVacancies(atoms.size()))
                        return Error::LimitExceeded;
                }
                checkCanceled(config, ++iteration);
                nextExpected.increment();
            }
            nextExpected.increment();
        }
        else {  // a second atom at the same lattice site
            if(isPre && std::get<1>(pre) == ar) {
                auto isPreReal = std::get<0>(pre) > curOffset;
                vacancies.emplace_back(ar, false);  // dummy vacancy
                interstitials.emplace_back(std::get<1>(pre), std::get<2>(pre), isPreReal);
                interstitials.emplace_back(ar, c, !isPreReal);  // both atoms, as for a dumbbell
                vacSias.push_back(interstitials.size());
            }
            else {
                if(boundaryPred(ar, nextExpected.minCur(), nextExpected.maxCur(), boundaryThresh) == false) {
                    if(vacSias.size() > 0 && cmpApprox(std::get<1>(pre), ar) == 0) {
                        interstitials.emplace_back(ar, c, true);
                        vacSias[vacSias.size() - 1] = interstitials.size();
                    }
                    else {
                        freeInterstitials.emplace_back(ar, c, true);
                    }
                }
            }
            if(config.safeRunChecks && interstitials.size() * extraFactor > atoms.size())
                return Error::SiaOverflow;
            isPre = false;
        }
    }
    if(config.safeRunChecks) {
        if(interstitials.size() * extraFactor > atoms.size() || vacancies.size() * extraFactor > atoms.size())
            return Error::DefectOverflow;
        if(interThresh.size() > extraFactor * interstitials.size())
            return Error::ThreshOverflow;
        if(interstitials.size() != vacancies.size()) {
            // Every vacancy is pushed together with an entry of vacSias and an interstitial is only added by the dumbbell
            // branch (which also adds a vacancy) or when vacSias is not empty, so vacancies is not empty here.
            if((int(interstitials.size()) / int(vacancies.size())) > extraFactor)
                warnings.push_back("interstitials and vacancies have different sizes (i, v, interThresh): " +
                    std::to_string(interstitials.size()) + ", " + std::to_string(vacancies.size()) + ", " + std::to_string(interThresh.size()));
            if(interstitials.size() * (extraFactor / 10) < vacancies.size() || vacancies.size() * (extraFactor / 10) < interstitials.size())
                return Error::SiaVacDiffOverflow;
        }
    }
    atoms.clear();
    defects.clear();
    defects.reserve(2 * vacancies.size());
    auto vacCleanSave = vacancies;
    auto anchor2coord = [&latConst](Coords c) {
        for(auto& x : c) x *= latConst;
        return c;
    };
    auto count = 1;
    for(auto& it : vacancies)
        for(auto& x : std::get<0>(it))
            x *= latConst;
    const size_t firstFree = interstitials.size();
    for(const auto& it : freeInterstitials)
        interstitials.push_back(it);
    clean(interstitials, vacancies, latConst);
    // The original exports freeInterstitials below, not the copies that clean() marked as recombined.
    if(!config.faithfulToOriginal)
        for(size_t k = 0; k < freeInterstitials.size(); k++)
            std::get<2>(freeInterstitials[k]) = std::get<2>(interstitials[firstFree + k]);
    for(size_t i = 0; i < vacancies.size(); i++) {
        auto& it = vacancies[i];
        defects.emplace_back(std::get<0>(it), false, count++, std::get<1>(it));
        for(auto j = (i > 0) ? vacSias[i - 1] : 0; j < vacSias[i]; j++) {
            auto& jt = interstitials[j];
            defects.emplace_back(std::get<1>(jt), true, count++, std::get<2>(jt));
        }
    }
    int extraDefects = 0;
    int maxExtraDefects = interstitials.size() * 3;
    if(maxExtraDefects > (int)interThresh.size())
        maxExtraDefects = interThresh.size();
    std::nth_element(interThresh.begin(), interThresh.begin() + maxExtraDefects, interThresh.end(),
        [](const auto& a, const auto& b) { return std::get<0>(a) > std::get<0>(b); });
    for(const auto& it : interThresh) {
        if(!existAnchorInter(std::get<1>(it), vacCleanSave)) {
            extraDefects++;
            if(config.safeRunChecks && extraDefects > maxExtraDefects) continue;
            defects.emplace_back(anchor2coord(std::get<1>(it)), false, count++, false);
            defects.emplace_back(std::get<2>(it), true, count++, false);
        }
    }
    for(const auto& jt : freeInterstitials)
        defects.emplace_back(std::get<1>(jt), true, count++, std::get<2>(jt));
    if(config.safeRunChecks && extraDefects > (int)interstitials.size() && extraDefects > maxExtraDefects)
        warnings.push_back("Some threshold based defects ignored. Too many threshold based defects. (i, v, extraI): " +
            std::to_string(interstitials.size()) + ", " + std::to_string(vacancies.size()) + ", " + std::to_string(extraDefects));
    return Error::None;
}

/// Groups defects into clusters (groupDefects): surviving vacancies up to twice the first-neighbor distance, any
/// other pair up to a0.
std::vector<DefectT> groupDefects(const std::vector<DefectT>& defects, double latticeConst, const Config& config)
{
    auto nn = (std::sqrt(3) * latticeConst) / 2 + epsilon;
    auto nn2sqr = (latticeConst * latticeConst) + epsilon;
    auto nn4sqr = (nn * nn) * 4;
    auto pred = [nn2sqr, nn4sqr](const DefectT& a, const DefectT& b) {
        if(!std::get<1>(a) && !std::get<1>(b) && std::get<3>(a) && std::get<3>(b))
            return calcDistSqr(std::get<0>(a), std::get<0>(b)) < nn4sqr;
        return calcDistSqr(std::get<0>(a), std::get<0>(b)) < nn2sqr;
    };
    UnionFind uf;
    size_t iteration = 0;
    for(const auto& it : defects) {
        // uniteIf scans all previous defects; check often enough for a responsive cancel.
        if(config.checkCanceled && ++iteration % 64 == 0)
            config.checkCanceled();
        uf.uniteIf(it, pred);
    }
    return uf.getAll();
}

}   // End of anonymous namespace

Result findDefects(const std::vector<Coords>& atomPositions, double latticeConst, const Config& config)
{
    Result result;
    if(atomPositions.empty())
        return result;

    // getAtomsTime with originType = 1: a single combination of estimated origin and given lattice constant.
    const Coords origin = estimateOrigin(atomPositions, latticeConst);
    AddOffset obj{latticeConst, origin};
    std::vector<OffsetCoords> atoms;
    atoms.reserve(atomPositions.size());
    std::transform(atomPositions.begin(), atomPositions.end(), std::back_inserter(atoms), obj);

    std::vector<DefectT> defects;
    result.error = atoms2defects(atoms, latticeConst, config, defects, result.warnings);
    if(result.error != Error::None)
        return result;

    // processTimeFile
    if(defects.size() > maxDefects(atomPositions.size())) {
        result.error = Error::LimitExceeded;
        return result;
    }
    defects = groupDefects(defects, latticeConst, config);
    std::map<int, ClusterSize> clusterSizeMap;     // clusterSizes
    for(const auto& it : defects) {
        auto& cs = clusterSizeMap[std::get<2>(it)];
        cs.all++;
        if(!std::get<3>(it)) continue;
        if(std::get<1>(it)) cs.surviving++;
        else cs.surviving--;
    }
    if(config.filterZeroSizeClusters) {     // filterZeroClusters
        defects.erase(std::remove_if(defects.begin(), defects.end(), [&clusterSizeMap](const DefectT& d) {
            return clusterSizeMap[std::get<2>(d)].surviving == 0;
        }), defects.end());
    }
    for(auto& it : defects) {    // ignoreSmallClusters
        const auto& cs = clusterSizeMap[std::get<2>(it)];
        if(std::abs(cs.surviving) < minClusterSize && cs.all < minClusterPoints)
            std::get<2>(it) = 0;
    }
    for(const auto& it : defects)    // clusterMapping
        if(std::get<2>(it) != 0)
            result.clusters[std::get<2>(it)] = clusterSizeMap[std::get<2>(it)];

    // getNDefectsAndClusterFractions
    int inClusterI = 0, inClusterV = 0, singlesI = 0, singlesV = 0;
    for(const auto& it : defects) {
        if(!std::get<3>(it)) continue;
        if(std::get<2>(it) == 0) {
            if(std::get<1>(it)) singlesI++;
            else singlesV++;
        }
        else {
            if(std::get<1>(it)) inClusterI++;
            else inClusterV++;
        }
    }
    result.nDefects = inClusterI + singlesI;
    result.inClusterFractionI = (result.nDefects > 0) ? (double)(inClusterI) * 100.0 / result.nDefects : 0;
    // The original divides by the interstitials (results.cpp keeps inClusterV + singlesV commented out).
    const int nV = config.faithfulToOriginal ? result.nDefects : inClusterV + singlesV;
    result.inClusterFractionV = (nV > 0) ? (double)(inClusterV) * 100.0 / nV : 0;

    // getMaxClusterSizes
    int maxV = 0;
    for(const auto& it : result.clusters) {
        const int sz = it.second.surviving;
        if(sz > 0 && sz > result.maxClusterSizeI)
            result.maxClusterSizeI = sz;
        else if(sz < 0 && sz < maxV)
            maxV = sz;
    }
    result.maxClusterSizeV = std::abs(maxV);
    result.defects = std::move(defects);
    return result;
}

std::string errorText(Error error)
{
    switch(error) {
    case Error::None: return "success.";
    case Error::VacOverflow: return "Too many vacancies, might be due to wrong lattice constant or offset.";
    case Error::SiaOverflow: return "Too many interstitials, might be due to wrong lattice constant or offset.";
    case Error::DefectOverflow: return "Too many defects, might be due to wrong lattice constant or offset.";
    case Error::ThreshOverflow: return "Too many threshold based defects, might be due to wrong lattice constant or offset.";
    case Error::SiaVacDiffOverflow: return "Huge difference in number of interstitials & vacancies. Might be due to wrong lattice constant or offset.";
    case Error::LimitExceeded: return "Too many defects for a crystal (more than 10 % of the atoms as vacancies or 20 % as defects). "
        "The lattice constant, the orientation of the crystal along the cell axes or the positions (atoms far outside the crystal, "
        "unwrapped coordinates) look wrong.";
    }
    return "Unknown Error.";
}

}   // End of namespace
