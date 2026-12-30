// Native port of the ML-VAC crystal graph, numbering and local refill.
// Equations and cutoffs follow software/mlvac/detector_v4 at afafe0a9.
#include "MLVacCrystal.h"
#include <algorithm>
#include <limits>
#include <map>
#include <numeric>
#include <new>
#include <optional>
#include <queue>
#include <random>
#include <set>
#include <stdexcept>
#include <tuple>

namespace Kink::MLVac {
namespace {
using Ids = std::vector<int>;
using Mask = std::vector<unsigned char>;
using Values = std::vector<double>;
constexpr double inf = std::numeric_limits<double>::infinity();
constexpr double pi = 3.14159265358979323846;
constexpr double matchTolerance = .35, around = 2.5, sound = 1.3, clearSite = 1.4;
constexpr int minBonds = 6;
double sq(double a) { return a * a; }
int len(const auto& a) { return int(a.size()); }
Ids range(int n)
{
    Ids a(n);
    std::iota(a.begin(), a.end(), 0);
    return a;
}

struct Mat {
    V r[3]{};
    V& operator[](int i) { return r[i]; }
    V operator[](int i) const { return r[i]; }
    V operator*(V q) const { return {r[0].dot(q), r[1].dot(q), r[2].dot(q)}; }
    Mat operator*(double q) const { return {r[0] * q, r[1] * q, r[2] * q}; }
    Mat transpose() const
    {
        Mat a;
        for(int i = 0; i < 3; ++i)
            for(int j = 0; j < 3; ++j) a[i][j] = r[j][i];
        return a;
    }
    Mat operator*(Mat q) const
    {
        Mat a = q.transpose();
        return {a * r[0], a * r[1], a * r[2]};
    }
    Mat& operator+=(const Mat& a)
    {
        for(int i = 0; i < 3; ++i) r[i] += a[i];
        return *this;
    }
    double det() const { return r[0].dot(r[1].cross(r[2])); }
    double norm2() const { return r[0].norm2() + r[1].norm2() + r[2].norm2(); }
    Mat adj() const { return Mat{r[1].cross(r[2]), r[2].cross(r[0]), r[0].cross(r[1])}.transpose(); }
    Mat inv() const
    {
        double d = det();
        if(!(std::abs(d) > 1e-16)) throw std::runtime_error("Singular crystal gradient.");
        return adj() * (1 / d);
    }
};
Mat diag(V q) { return Mat{V{q[0], 0, 0}, V{0, q[1], 0}, V{0, 0, q[2]}}; }
const Mat identity = diag({1, 1, 1});
Mat outer(V a, V b) { return Mat{b * a[0], b * a[1], b * a[2]}; }

struct Union {
    Ids parent;
    explicit Union(int n) : parent(range(n)) {}
    int root(int i)
    {
        while(i != parent[i]) {
            parent[i] = parent[parent[i]];
            i = parent[i];
        }
        return i;
    }
    bool join(int i, int j)
    {
        i = root(i);
        j = root(j);
        if(i == j) return false;
        parent[std::max(i, j)] = std::min(i, j);
        return true;
    }
};

// Median-split kd tree. Bound the minimum-image distance to each node's box,
// so a point near a periodic face is visited once, with no ghost particles.
class Tree
{
    struct Node {
        V center, extent;
        int begin, end, left = -1, right = -1;
    };
    const Points& x;
    V box;
    Ids order;
    std::vector<Node> nodes;
    int build(int a, int b)
    {
        V lo = x[order[a]], hi = lo;
        for(int i = a + 1; i < b; ++i)
            for(int k = 0; k < 3; ++k) {
                double u = x[order[i]][k];
                lo[k] = std::min(lo[k], u);
                hi[k] = std::max(hi[k], u);
            }
        int id = len(nodes);
        V extent = (hi - lo) * .5;
        nodes.push_back({(hi + lo) * .5, extent, a, b});
        if(b - a > 12) {
            int axis = extent[0] > extent[1] ? 0 : 1;
            if(extent[2] > extent[axis]) axis = 2;
            int m = (a + b) / 2;
            std::nth_element(order.begin() + a, order.begin() + m, order.begin() + b,
                             [&](int i, int j) { return x[i][axis] < x[j][axis]; });
            int l = build(a, m), r = build(m, b);
            nodes[id].left = l;
            nodes[id].right = r;
        }
        return id;
    }
    double bound(int n, V p) const
    {
        auto& t = nodes[n];
        V d = (p - t.center).delta(box);
        double s = 0;
        for(int k = 0; k < 3; ++k) s += sq(std::max(0., std::abs(d[k]) - t.extent[k]));
        return s;
    }
    template<class Visit>
    void visit(int n, V p, double& limit, Visit& f) const
    {
        const auto& t = nodes[n];
        if(t.left < 0) {
            for(int a = t.begin; a < t.end; ++a) {
                int i = order[a];
                double d = (x[i] - p).delta(box).norm2();
                if(d <= limit) f(i, d);
            }
        }
        else {
            int a = t.left, b = t.right;
            double u = bound(a, p), v = bound(b, p);
            if(u > v) {
                std::swap(a, b);
                std::swap(u, v);
            }
            if(u <= limit + 1e-12) visit(a, p, limit, f);
            if(v <= limit + 1e-12) visit(b, p, limit, f);
        }
    }

public:
    Tree(const Points& pts, V L) : Tree(pts, L, range(len(pts))) {}
    Tree(const Points& pts, V L, Ids ids) : x(pts), box(L), order(std::move(ids))
    {
        if(!order.empty()) build(0, len(order));
    }
    Ids near(V p, double r) const
    {
        Ids ids;
        double limit = r * r;
        auto add = [&](int i, double) { ids.push_back(i); };
        if(!nodes.empty()) visit(0, p, limit, add);
        std::sort(ids.begin(), ids.end());
        return ids;
    }
    double distance(V p) const
    {
        double limit = inf;
        auto add = [&](int, double d) { limit = d; };
        if(!nodes.empty()) visit(0, p, limit, add);
        return std::sqrt(limit);
    }
    Ids closest(V p, int count) const
    {
        std::priority_queue<std::pair<double, int>> heap;
        double limit = inf;
        auto add = [&](int i, double d) {
            heap.emplace(d, i);
            if(int(heap.size()) > count) heap.pop();
            if(int(heap.size()) == count) limit = heap.top().first;
        };
        if(!nodes.empty() && count > 0) visit(0, p, limit, add);
        Ids ids(heap.size());
        for(int i = len(ids) - 1; i >= 0; --i) {
            ids[i] = heap.top().second;
            heap.pop();
        }
        return ids;
    }
};

Ids pieces(const Points& x, V L, double r)
{
    Tree tree(x, L);
    Union group(len(x));
    for(int i = 0; i < len(x); ++i)
        for(int j : tree.near(x[i], r))
            if(i < j) group.join(i, j);
    for(int i = 0; i < len(x); ++i) group.root(i);
    return group.parent;
}

double median(Values a)
{
    if(a.empty()) throw std::runtime_error("No reliable crystal sites for the displacement fit.");
    auto m = a.begin() + a.size() / 2;
    std::nth_element(a.begin(), m, a.end());
    return a.size() % 2 ? *m : (*m + *std::max_element(a.begin(), m)) * .5;
}

// Factors that take the {200} planes along each axis of the box to a0 / 2, or false if they are not seen along all three.
// A fixed sample finds the peak and all the atoms refine it.
bool latticeScale(const Points& x, double a0, Check check, V& result)
{
    Ids sample = range(len(x));
    if(sample.size() > 20000) {
        std::mt19937 rng(0);
        std::shuffle(sample.begin(), sample.end(), rng);
        sample.resize(20000);
    }
    const Ids all = range(len(x));
    for(int k = 0; k < 3; ++k) {
        auto peak = [&](double a, const Ids& atoms) {
            double re = 0, im = 0;
            for(int i : atoms) {
                double t = 4 * pi * x[i][k] / a;
                re += std::cos(t);
                im += std::sin(t);
            }
            return std::hypot(re, im);
        };
        Values signal(801);
        for(int j = 0; j <= 800; ++j) {
            if(j % 16 == 0) check();
            signal[j] = peak(a0 * (.6 + .001 * j), sample);
        }
        double threshold = .9 * *std::max_element(signal.begin(), signal.end());
        int j = 799;
        while(j > 0 && !(signal[j] >= threshold && signal[j] >= signal[j - 1] && signal[j] >= signal[j + 1])) --j;
        if(!j) return false;
        // The sample only finds the peak. In hot crystals the walks around the box notice an error of 2e-4 in the scale.
        double lo = a0 * (.598 + .001 * j), hi = a0 * (.602 + .001 * j);
        for(int t = 0; t < 24; ++t) {
            check();
            double u = (2 * lo + hi) / 3, v = (lo + 2 * hi) / 3;
            if(peak(u, all) < peak(v, all))
                lo = u;
            else
                hi = v;
        }
        result[k] = 2 * a0 / (lo + hi);
        // At least 0.05 in crystals that flowed, at most 0.003 in turned ones. Atoms without order give 1 / sqrt(n).
        if(peak(a0 / result[k], all) / len(x) < std::max(.02, 5 / std::sqrt(double(len(x))))) return false;
    }
    return true;
}

bool latticeVector(V p, bool bcc)
{
    auto odd = [](double v) { return std::fmod(std::abs(v), 2.) == 1.; };
    return bcc ? odd(p[0]) == odd(p[1]) && odd(p[1]) == odd(p[2]) : !odd(p[0] + p[1] + p[2]);
}
Points cube(int n)
{
    Points g;
    for(double a = -n; a <= n; ++a)
        for(double b = -n; b <= n; ++b)
            for(double c = -n; c <= n; ++c) g.push_back({a, b, c});
    return g;
}
Points vectors(bool bcc)
{
    Points b;
    for(V q : cube(2))
        if(bcc ? (q.norm2() == 3 || q.norm2() == 4) : q.norm2() == 2) b.push_back(q);
    return b;
}

struct Match {
    std::array<int, 14> to;
    std::array<double, 14> miss;
    Match()
    {
        to.fill(-1);
        miss.fill(inf);
    }
    double score(int nb, double tol) const
    {
        int count = 0;
        double cost = 0;
        for(int k = 0; k < nb; ++k)
            if(to[k] >= 0) {
                ++count;
                cost += miss[k];
            }
        return count - cost / tol / (nb + 1);
    }
};
Match match(const Points& d, const Points& basis, const Mat& G, double tol)
{
    V ideal[14];
    for(int k = 0; k < len(basis); ++k) ideal[k] = G * basis[k];
    Match m;
    for(int a = 0; a < len(d); ++a) {
        int best = -1;
        double error = tol * tol;
        for(int k = 0; k < len(basis); ++k) {
            double s = (d[a] - ideal[k]).norm2();
            if(s < error) {
                best = k;
                error = s;
            }
        }
        if(best >= 0 && std::sqrt(error) < m.miss[best]) {
            m.to[best] = a;
            m.miss[best] = std::sqrt(error);
        }
    }
    return m;
}
bool fitGradient(const Points& basis, const Points& d, const Match& m, double cutoff, Mat& result)
{
    Mat p, q;
    int count = 0;
    for(int k = 0; k < len(basis); ++k)
        if(m.to[k] >= 0) {
            ++count;
            p += outer(basis[k], basis[k]);
            q += outer(d[m.to[k]], basis[k]);
        }
    if(count < minBonds || p.det() <= cutoff) return false;
    result = q * p.inv();
    return true;
}

struct Edge {
    int j, k;
    double miss;
    bool tree = false;
};
using Graph = std::vector<std::vector<Edge>>;
struct Crystal {
    Points x;
    V L, rest{1, 1, 1};
    double a0, d1, link;
    bool bcc;
    Check check;
    int n, nb;
    Points B, ideal;
    Mat M, F, N, H;
    Graph graph;
    Mask inside, half, sharp;
    Points lab, image, slips, sites;
    V home(V q) const;
    int index(V q) const;
    Ids site, own;
    Values depth;
    Result out;
    Crystal(Points pts, V box, double a, bool b, Check cancel)
        : x(std::move(pts)),
          L(box),
          a0(a),
          d1(a * (b ? std::sqrt(.75) : std::sqrt(.5))),
          link(1.2 * (b ? a : d1)),
          bcc(b),
          check(cancel),
          n(len(x)),
          nb(b ? 14 : 12),
          B(vectors(b)),
          ideal(B)
    {
        for(auto& v : ideal) v = v * (a0 * .5);
    }
    V step(int i, int j) const { return (x[j] - x[i]).delta(L); }
    V shift(int i, int j) const { return ((x[i] - x[j]) / L).round(); }
    Graph bonds(const Tree& tree, Mat initial) const;
    Mat orientation(const Points& x, const Points& odd) const;
    void prepare();
    bool alongAxes() const;
    void periods();
    void number();
    void minimize();
    void straighten(V b);
    void surfaces();
    Points holes(const Tree& tree) const;
    void halves(const Tree& tree, const Points& holes);
    Points missing(int i, const Tree& tree) const;
    struct Vote {
        double value = 0;
        V pos;
        int count = 0;
    };
    double room(V c, const Tree& tree) const;
    std::vector<Vote> empty(const Points& p, const Tree& tree) const;
    Points patchSites(const Tree& tree, Points centers) const;
    void local(const Points& centers);
    void fill(const Tree& tree, int layers, int focus);
    void view(int layers, int focus, const Ids& extras, const Points& p, const Ids& assignment);
};

Graph Crystal::bonds(const Tree& tree, Mat initial) const
{
    const double tol = matchTolerance * d1;
    double longest = 0;
    for(V v : ideal) longest = std::max(longest, (initial * v).norm());
    std::vector<Match> row(n);
    auto neighbors = [&](int i, double radius, Ids& ids, Points& d) {
        ids = tree.near(x[i], radius);
        std::erase(ids, i);
        d.clear();
        for(int j : ids) d.push_back(step(i, j));
    };
    auto store = [&](int i, Match m, const Ids& ids) {
        for(int& j : m.to)
            if(j >= 0) j = ids[j];
        row[i] = m;
    };
    Ids ids;
    Points d;
    for(int i = 0; i < n; ++i) {
        if(i % 512 == 0) check();
        neighbors(i, longest + tol, ids, d);
        store(i, match(d, ideal, initial, tol), ids);
    }
    auto reciprocal = [&](int i, int k) {
        int j = row[i].to[k];
        return j >= 0 && row[j].to[nb - 1 - k] == i;
    };
    std::vector<Mat> gradient(n, initial);
    Mask fitted(n);
    Ids previous;
    for(int turn = 0; turn < 12; ++turn) {
        Mask full(n);
        Values worth(n);
        Ids need, state;
        for(int i = 0; i < n; ++i) {
            int count = 0;
            double cost = 0;
            Mat p, q;
            for(int k = 0; k < nb; ++k) {
                if(reciprocal(i, k)) {
                    ++count;
                    cost += row[i].miss[k];
                }
                int j = row[i].to[k];
                if(j >= 0) {
                    p += outer(ideal[k], ideal[k]);
                    q += outer(step(i, j), ideal[k]);
                }
            }
            full[i] = count == nb;
            if(!full[i]) {
                need.push_back(i);
                state.insert(state.end(), row[i].to.begin(), row[i].to.begin() + nb);
            }
            // An atom that got all its bonds keeps the gradient with which it found them.
            if(!full[i] || !fitted[i]) {
                fitted[i] = std::count_if(row[i].to.begin(), row[i].to.end(), [](int a) { return a >= 0; }) >= minBonds &&
                            p.det() > .05 * std::pow(a0, 6);
                gradient[i] = fitted[i] ? q * p.inv() : initial;
            }
            if(fitted[i] && count) worth[i] = count - .5 * cost / count / tol;
        }
        if(need.empty() || state == previous || (turn > 2 && len(need) == n)) break;
        previous = std::move(state);
        for(int i : need) {
            if(i % 256 == 0) check();
            neighbors(i, 1.5 * longest, ids, d);
            Mat mean, complete, best;
            double total = 0, whole = 0, high = 0;
            for(int a = 0; a < len(ids); ++a)
                if(d[a].norm() < 1.25 * longest) {
                    int j = ids[a];
                    double w = worth[j];
                    mean += gradient[j] * w;
                    total += w;
                    if(full[j]) {
                        complete += gradient[j] * w;
                        whole += w;
                    }
                    if(w > high) {
                        high = w;
                        best = gradient[j];
                    }
                }
            double score = -inf;
            auto attempt = [&](Mat G) {
                auto candidate = match(d, ideal, G, tol);
                double s = candidate.score(nb, tol);
                if(s > score + 1e-9) {
                    score = s;
                    store(i, candidate, ids);
                }
            };
            attempt(gradient[i]);
            if(total) attempt(mean * (1 / total));
            if(whole) attempt(complete * (1 / whole));
            if(high) attempt(best);
            attempt(initial);
        }
    }
    Graph g(n);
    for(int i = 0; i < n; ++i)
        for(int k = 0; k < nb; ++k)
            if(reciprocal(i, k)) g[i].push_back({row[i].to[k], k, row[i].miss[k]});
    return g;
}

// Fit the orientation using neighbor pairs, then project the covariance onto SO(3). The atoms far from the
// places in odd propose it. The points are not periodic.
Mat Crystal::orientation(const Points& x, const Points& odd) const
{
    Ids seeds;
    double maxLength = link / 1.2, tol = matchTolerance * d1;
    V big = L * 10.;
    Tree far(odd, big), plain(x, big);
    for(int i = 0; i < len(x); ++i)
        if(len(plain.near(x[i], 1.25 * maxLength)) > nb) seeds.push_back(i);
    Values dist(x.size());
    for(int i : seeds) dist[i] = far.distance(x[i]);
    std::stable_sort(seeds.begin(), seeds.end(), [&](int i, int j) { return dist[i] > dist[j]; });
    if(len(seeds) > 24) seeds.resize(24);
    auto frame = [](V a, V b) {
        V u = a * (1 / a.norm()), c = a.cross(b), v = c * (1 / c.norm());
        return Mat{u, v, u.cross(v)}.transpose();
    };
    Mat rot = identity;
    int best = -1;
    for(int i : seeds) {
        check();
        auto q = plain.closest(x[i], nb + 1);
        // The closest atom is a first neighbor. In BCC the list of ideal bonds starts with a second one.
        V u = x[q[1]] - x[i], a = *std::min_element(ideal.begin(), ideal.end(), [](V p, V q) { return p.norm2() < q.norm2(); });
        if(u.norm() == 0) continue;
        Mat winner = identity;
        double cost = inf;
        for(int j : q) {
            V v = x[j] - x[i];
            double angle = v.dot(u) / (v.norm() * u.norm());
            if(!(angle > .2 && angle < .95)) continue;
            for(V b : ideal) {
                double c = b.dot(a) / (b.norm() * a.norm());
                if(c <= .3 || c >= .9) continue;
                Mat R = frame(u, v) * frame(a, b).transpose();
                double sum = 0;
                for(V h : ideal) sum += std::min(tol, plain.distance(x[i] + R * h));
                if(sum < cost) {
                    cost = sum;
                    winner = R;
                }
            }
        }
        Mat covariance;
        for(V h : ideal) {
            V p = x[i] + winner * h;
            int j = plain.closest(p, 1)[0];
            if((x[j] - p).norm() < tol) covariance += outer(x[j] - x[i], h);
        }
        if(covariance.det() > 1e-12) {
            winner = covariance;
            for(int k = 0; k < 16; ++k) {
                Mat inv = winner.inv().transpose();
                winner += inv;
                winner = winner * .5;
            }
        }
        int hits = 0;
        for(int j : seeds)
            for(V h : ideal) hits += plain.distance(x[j] + winner * h) < tol;
        if(hits > best) {
            rot = winner;
            best = hits;
        }
    }
    Mat result = rot;
    double score = -inf;
    for(V a : cube(1))
        if(a.norm2() == 1)
            for(V b : cube(1))
                if(b.norm2() == 1 && a.dot(b) == 0) {
                    Mat R = rot * Mat{a, b, a.cross(b)};
                    double trace = R[0][0] + R[1][1] + R[2][2];
                    if(trace > score) {
                        score = trace;
                        result = R;
                    }
                }
    return result;
}

Mat leastStrain(Mat F, bool bcc)
{
    Points v;
    for(V q : cube(4))
        if(latticeVector(q, bcc) && q.norm2()) v.push_back(q);
    std::stable_sort(v.begin(), v.end(), [&](V a, V b) { return (F * a).norm2() < (F * b).norm2(); });
    v.resize(26);
    double t = bcc ? -1 : 0;
    Mat b{V{t, 1, 1}, V{1, t, 1}, V{1, 1, t}};
    Mat inv = b.inv(), result = F;
    double best = (1 - 1e-6) * F.norm2();
    for(V a : v)
        for(V c : v)
            for(V d : v) {
                Mat Q{a, c, d};
                if(Q.det() != b.det()) continue;
                Mat G = F * (inv * Q).transpose();
                if(G.norm2() < best) {
                    best = G.norm2();
                    result = G;
                }
            }
    return result;
}

// Find the largest connected component and integrate lattice vectors and image
// shifts along a breadth-first traversal. A closing edge measures a box period.
int walk(const Crystal& c, int least, bool tree, Mask& inside, Points& lab, Points& image)
{
    int n = c.n;
    Union parts(n);
    for(int i = 0; i < n; ++i)
        if(len(c.graph[i]) >= least)
            for(auto e : c.graph[i])
                if((!tree || e.tree) && len(c.graph[e.j]) >= least) parts.join(i, e.j);
    Ids size(n);
    for(int i = 0; i < n; ++i)
        if(len(c.graph[i]) >= least) ++size[parts.root(i)];
    int root = int(std::max_element(size.begin(), size.end()) - size.begin());
    for(int i = 0; i < n; ++i)
        if(tree && parts.root(i) == parts.root(root) && c.depth[i] > c.depth[root]) root = i;
    inside.assign(n, 0);
    lab.assign(n, {});
    image.assign(n, {});
    Ids queue{root};
    inside[root] = 1;
    for(int t = 0; t < len(queue); ++t) {
        int i = queue[t];
        auto edges = c.graph[i];
        std::sort(edges.begin(), edges.end(), [](Edge a, Edge b) { return a.j < b.j; });
        for(auto e : edges)
            if(!inside[e.j] && (!tree || e.tree) && len(c.graph[e.j]) >= least) {
                lab[e.j] = lab[i] + c.B[e.k];
                image[e.j] = image[i] + c.shift(i, e.j);
                inside[e.j] = 1;
                queue.push_back(e.j);
            }
    }
    return root;
}

// Bonds from the axes of the box or, if they leave most atoms incomplete, from the measured orientation.
void Crystal::prepare()
{
    Tree tree(x, L);
    graph = bonds(tree, identity);
    auto full = [&](const Graph& g) { return std::count_if(g.begin(), g.end(), [&](auto& a) { return len(a) == nb; }); };
    if(full(graph) * 2 < n) {
        Points odd;
        for(V p : x)
            if(len(tree.near(p, link)) != nb + 1) odd.push_back(p);
        if(odd.empty()) odd.push_back({});
        auto rotated = bonds(tree, orientation(x, odd));
        if(full(rotated) > full(graph)) graph = std::move(rotated);
    }
}

// Whether the bonds confirm that the cube axes are those of the box and the scale is right. Other planes than {200}
// also give a peak, as {110} at 0.71 a0.
bool Crystal::alongAxes() const
{
    Mat p, q;
    int count = 0;
    for(int i = 0; i < n; ++i)
        if(len(graph[i]) == nb) {
            ++count;
            for(auto e : graph[i]) {
                p += outer(ideal[e.k], ideal[e.k]);
                q += outer(step(i, e.j), ideal[e.k]);
            }
        }
    if(!count) return false;
    Mat G = q * p.inv();
    for(int a = 0; a < 3; ++a)
        for(int b = 0; b < 3; ++b)
            if(std::abs(G[a][b] - (a == b)) >= .15) return false;
    return true;
}

void Crystal::periods()
{
    Mat mean;
    double volume = 0, den = 0;
    for(V a : ideal) den += sq(a[0]);
    int count = 0;
    for(int i = 0; i < n; ++i)
        if(len(graph[i]) == nb) {
            Mat g;
            for(auto e : graph[i]) g += outer(step(i, e.j), ideal[e.k]);
            g = g * (1 / den);
            mean += g;
            volume += std::abs(g.det());
            ++count;
        }
    if(count == 0 || !(volume > 0)) throw std::runtime_error("No complete atomic neighborhood. Check a0 and lattice.");
    volume = L[0] * L[1] * L[2] * std::pow(2 / a0, 3) * count / volume;
    Mat cell = (mean * (1. / count)).inv() * diag(L * (2 / a0));
    using Votes = std::vector<std::pair<V, double>>;
    std::array<Votes, 3> found;
    bool all = false;
    for(int least = nb; least >= minBonds; --least) {
        check();
        walk(*this, least, false, inside, lab, image);
        std::array<std::map<V, int>, 3> votes;
        for(int i = 0; i < n; ++i)
            if(inside[i])
                for(auto e : graph[i])
                    if(inside[e.j]) {
                        V turn = image[i] + shift(i, e.j) - image[e.j];
                        if(turn.norm2() != 1) continue;
                        for(int k = 0; k < 3; ++k)
                            if(turn[k]) ++votes[k][(lab[i] + B[e.k] - lab[e.j]) * turn[k]];
                    }
        all = true;
        for(int k = 0; k < 3; ++k) {
            auto& v = found[k];
            v.clear();
            int sum = 0;
            for(auto& h : votes[k]) sum += h.second;
            for(auto& h : votes[k])
                if(h.second >= .02 * sum) v.emplace_back(h.first, double(h.second) / sum);
            std::stable_sort(v.begin(), v.end(), [](auto a, auto b) { return a.second > b.second; });
            if(v.empty()) all = false;
        }
        if(all) break;
    }
    for(int k = 0; k < 3; ++k)
        if(found[k].empty()) {
            V q = cell.transpose()[k], nearest;
            double best = inf;
            for(V r : cube(1)) {
                V h = q.round() + r;
                if(latticeVector(h, bcc) && (q - h).norm2() < best) {
                    nearest = h;
                    best = (q - h).norm2();
                }
            }
            found[k].emplace_back(nearest, 1.);
        }
    struct Vote {
        double sum = 0, maximum = 0;
        Mat matrix;
    };
    std::map<double, Vote> votes;
    for(auto [p, f] : found[0])
        for(auto [q, g] : found[1])
            for(auto [r, h] : found[2]) {
                Mat A = Mat{p, q, r}.transpose();
                auto& vote = votes[std::abs(A.det())];
                vote.sum += f * g * h;
                if(f * g * h > vote.maximum) {
                    vote.maximum = f * g * h;
                    vote.matrix = A;
                }
            }
    Mat main = Mat{found[0][0].first, found[1][0].first, found[2][0].first}.transpose().adj();
    double plane = inf, minimum = inf;
    for(V a : main.r) {
        double maximum = 0;
        for(V b : B) maximum = std::max(maximum, std::abs(a.dot(b)));
        for(V b : B) {
            double z = std::abs(a.dot(b));
            if(z > maximum / 5) plane = std::min(plane, z);
            if(z > 0) minimum = std::min(minimum, z);
        }
    }
    double best = -inf, chosen = 0;
    for(auto& [det, v] : votes)
        if(det > 0) {
            double score = std::log(v.sum) - .5 * sq((det - volume) / plane / .3);
            if(score > best) {
                best = score;
                M = v.matrix;
                chosen = det;
            }
        }
    if(!chosen || chosen / (bcc ? 4 : 2) > std::numeric_limits<int>::max())
        throw std::runtime_error("Inconsistent crystal periods. Check the lattice and a0.");
    out.certain = all && std::abs(chosen - volume) < minimum * .5;
    for(auto& [det, v] : votes)
        if(det && det != chosen && v.sum >= votes[chosen].sum) out.certain = false;
    if(!out.certain)
        out.warnings.emplace_back(all ? "The lattice period votes and crystal volume disagree."
                                      : "Crystal does not span all periodic directions.");
    out.sites = int(chosen / (bcc ? 4 : 2));
    out.support = votes[chosen].sum;
}

// Minimum cuts move the discontinuities in the lattice labels towards the
// dislocation cores. Only vertices adjacent to a conflicting patch participate.
struct Cut {
    struct Arc {
        int to, reverse, capacity;
    };
    std::vector<std::vector<Arc>> edges;
    Ids level, next;
    explicit Cut(int n) : edges(n), level(n), next(n) {}
    void add(int a, int b, int cost)
    {
        if(cost <= 0) return;
        edges[a].push_back({b, len(edges[b]), cost});
        edges[b].push_back({a, len(edges[a]) - 1, 0});
    }
    int push(int i, int sink, int amount)
    {
        if(i == sink) return amount;
        for(int& k = next[i]; k < len(edges[i]); ++k) {
            Arc& e = edges[i][k];
            if(e.capacity && level[e.to] == level[i] + 1) {
                int delta = push(e.to, sink, std::min(amount, e.capacity));
                if(delta) {
                    e.capacity -= delta;
                    edges[e.to][e.reverse].capacity += delta;
                    return delta;
                }
            }
        }
        return 0;
    }
    Mask sinkSide(int source, int sink, Check check)
    {
        for(;;) {
            check();
            std::fill(level.begin(), level.end(), -1);
            level[source] = 0;
            Ids queue{source};
            for(int t = 0; t < len(queue); ++t)
                for(auto e : edges[queue[t]])
                    if(e.capacity && level[e.to] < 0) {
                        level[e.to] = level[queue[t]] + 1;
                        queue.push_back(e.to);
                    }
            if(level[sink] < 0) break;
            std::fill(next.begin(), next.end(), 0);
            while(push(source, sink, std::numeric_limits<int>::max())) {
            }
        }
        Mask move(edges.size());
        Ids q{sink};
        move[sink] = 1;
        for(int t = 0; t < len(q); ++t)
            for(auto e : edges[q[t]])
                if(!move[e.to] && edges[e.to][e.reverse].capacity) {
                    move[e.to] = 1;
                    q.push_back(e.to);
                }
        return move;
    }
};

void Crystal::minimize()
{
    struct Bond {
        int i, j, k;
        V jump;
    };
    std::vector<Bond> bonds;
    for(int i = 0; i < n; ++i)
        if(inside[i])
            for(auto e : graph[i])
                if(i < e.j) bonds.push_back({i, e.j, e.k, lab[i] + B[e.k] - lab[e.j] - M * (image[i] + shift(i, e.j) - image[e.j])});
    double v2 = B.front().norm2();
    auto price = [&](V jump, int k) {
        return int(std::nearbyint(100 * (std::abs(jump.dot(B[k])) / v2 + .2 * std::sqrt(jump.norm2() / v2))));
    };
    bool changed = true;
    while(changed) {
        changed = false;
        std::set<V> shifts;
        for(auto& e : bonds)
            if(e.jump.norm2() > 0 && e.jump.norm2() <= 4 * v2) {
                shifts.insert(e.jump);
                shifts.insert(-e.jump);
            }
        for(V g : shifts) {
            check();
            Mask part(n);
            for(auto& e : bonds)
                if(std::abs(e.jump.dot(g)) > .6 * g.norm2() && e.jump.norm2() <= 9 * v2) part[e.i] = part[e.j] = 1;
            for(int k = 0; k < 4; ++k) {
                auto prev = part;
                for(int i = 0; i < n; ++i)
                    if(prev[i])
                        for(auto e : graph[i]) part[e.j] = 1;
            }
            Ids name(n, -1), nodes;
            for(int i = 0; i < n; ++i)
                if(part[i]) {
                    name[i] = len(nodes);
                    nodes.push_back(i);
                }
            if(nodes.empty()) continue;
            int s = len(nodes), t = s + 1;
            Cut cut(t + 1);
            Ids pull(s);
            for(auto& e : bonds) {
                int i = name[e.i], j = name[e.j];
                if(i < 0 && j < 0) continue;
                int now = price(e.jump, e.k), first = price(e.jump + g, e.k) - now, second = price(e.jump - g, e.k) - now;
                if(i >= 0 && j >= 0) {
                    pull[i] += first;
                    pull[j] -= first;
                    cut.add(i, j, first + second);
                }
                else if(i >= 0)
                    pull[i] += first;
                else
                    pull[j] += second;
            }
            for(int i = 0; i < s; ++i) {
                cut.add(s, i, pull[i]);
                cut.add(i, t, -pull[i]);
            }
            auto side = cut.sinkSide(s, t, check);
            Mask move(n);
            for(int i = 0; i < s; ++i) move[nodes[i]] = side[i];
            long long gain = 0;
            for(auto& e : bonds)
                if(move[e.i] != move[e.j]) gain += price(e.jump, e.k) - price(e.jump + g * (move[e.i] - move[e.j]), e.k);
            if(gain > 0) {
                for(int i : nodes)
                    if(move[i]) lab[i] += g;
                for(auto& e : bonds) e.jump += g * (move[e.i] - move[e.j]);
                changed = true;
            }
        }
    }
}

// Periods, labels, and their adjugate are integral in half-cell units.
V Crystal::home(V q) const
{
    V a = (M.adj() * q) * (M.det() < 0 ? -1 : 1);
    for(double& z : a.v) z = std::floor(z / std::abs(M.det()));
    return q - M * a;
}
int Crystal::index(V q) const
{
    V key = home(q);
    auto it = std::lower_bound(sites.begin(), sites.end(), key);
    if(it == sites.end() || *it != key) throw std::runtime_error("Invalid lattice site number.");
    return int(it - sites.begin());
}

void Crystal::straighten(V b)
{
    V h = H * b;
    std::vector<Ids> at(sites.size());
    for(int i = 0; i < n; ++i)
        if(inside[i]) at[site[i]].push_back(i);
    Ids candidates;
    for(int i = 0; i < n; ++i)
        if(inside[i] && (at[site[i]].size() > 1 || depth[i] < 1.2 * h.norm())) candidates.push_back(i);
    auto steps = [&](int i, int j) {
        V d = step(i, j);
        double t = d.dot(h) / h.norm2();
        return (d - h * t).norm() < .75 * h.norm() ? t : std::numeric_limits<double>::quiet_NaN();
    };
    auto beyond = [&](int i, int way) {
        Ids same;
        int s = site[i];
        for(int room = 1; room <= len(sites); ++room) {
            s = index(sites[s] + b * way);
            if(s == site[i]) break;
            double more = 0;
            for(int j : at[s]) {
                double gap = way * steps(i, j) - room;
                if(std::abs(gap) < .5)
                    same.push_back(j);
                else if(!more && gap > .5 - room)
                    more = gap;
            }
            if(more || !same.empty()) return std::pair{same, more};
        }
        return std::pair{same, 0.};
    };
    for(int i : candidates) {
        check();
        if(!std::any_of(at[site[i]].begin(), at[site[i]].end(), [&](int j) { return steps(i, j) > .5; })) {
            auto [same, more] = beyond(i, 1);
            if(more <= 0 || !same.empty()) continue;
        }
        Ids found{i};
        while(true) {
            auto [same, more] = beyond(found.back(), -1);
            if(more || same.empty() || std::find(found.begin(), found.end(), same.back()) != found.end()) {
                if(more < 0)
                    for(int j : found) {
                        std::erase(at[site[j]], j);
                        lab[j] += -b;
                        site[j] = index(lab[j]);
                        at[site[j]].push_back(j);
                    }
                break;
            }
            found.insert(found.end(), same.begin(), same.end());
        }
    }
}

void Crystal::surfaces()
{
    struct Broken {
        int i, j;
        V b;
        double extra, part;
        bool flat = false;
        int group = -1;
    };
    std::vector<Broken> bad;
    auto collect = [&] {
        bad.clear();
        for(int i = 0; i < n; ++i)
            if(inside[i])
                for(auto e : graph[i]) {
                    V jump = lab[i] + B[e.k] - lab[e.j] - M * (image[i] + shift(i, e.j) - image[e.j]);
                    if(!jump.norm2()) continue;
                    V h = H * jump;
                    bad.push_back({i, e.j, jump < V{} ? -jump : jump, jump.dot(B[e.k]), (H * B[e.k] - step(i, e.j)).dot(h) / h.norm2()});
                }
    };
    struct Surface {
        V b;
        double sum = 0, size = 0, part = 0;
        int count = 0, region = -1;
        bool slip = false, loop = false;
    };
    auto classify = [&] {
        std::vector<Surface> group;
        if(bad.empty()) return group;
        std::map<V, Ids> byJump;
        Ids all;
        for(int k = 0; k < len(bad); ++k) {
            byJump[bad[k].b].push_back(k);
            all.push_back(bad[k].i);
        }
        auto unique = [](Ids& a) {
            std::sort(a.begin(), a.end());
            a.erase(std::unique(a.begin(), a.end()), a.end());
        };
        unique(all);
        auto regions = [&](const Ids& ids, double r) {
            Tree tree(x, L, ids);
            Union u(n);
            for(int i : ids)
                for(int j : tree.near(x[i], r))
                    if(i < j) u.join(i, j);
            for(int i : ids) u.root(i);
            return u.parent;
        };
        auto region = regions(all, 2 * around * d1);
        for(auto& [b, edges] : byJump) {
            check();
            Ids ids;
            std::map<int, int> names;
            Values sum(n), size(n);
            for(int k : edges) {
                auto& e = bad[k];
                ids.push_back(e.i);
                sum[e.i] += e.extra;
                size[e.i] += std::abs(e.extra);
            }
            unique(ids);
            auto piece = regions(ids, around * d1);
            Tree tree(x, L, ids);
            Mask flat(n);
            for(int i : ids) {
                double s = 0, w = 0;
                for(int j : tree.near(x[i], around * d1)) {
                    s += sum[j];
                    w += size[j];
                }
                flat[i] = std::abs(s) <= .5 * w;
            }
            for(int k : edges) {
                auto& e = bad[k];
                auto [it, added] = names.emplace(piece[e.i], len(group));
                if(added) group.push_back({b});
                e.group = it->second;
                e.flat = flat[e.i] && flat[e.j];
                auto& g = group[e.group];
                g.sum += e.extra;
                g.size += std::abs(e.extra);
                g.part += e.part;
                g.region = region[e.i];
                ++g.count;
            }
        }
        Ids counts(n);
        for(auto& g : group)
            if(g.sum <= .5 * g.size) counts[g.region] += g.count;
        for(auto& g : group) {
            bool loop = g.sum > .5 * g.size;
            bool isolated = g.count > .9 * (counts[g.region] + (loop ? g.count : 0));
            g.loop = isolated && loop;
            g.slip = isolated && std::abs(g.sum) <= .5 * g.size && g.part < .17 * g.count;
        }
        return group;
    };
    collect();
    for(auto& g : classify())
        if(g.slip && (slips.empty() || slips.back() != g.b)) slips.push_back(g.b);
    for(V b : slips) straighten(b);
    if(!slips.empty()) {
        collect();
        auto group = classify();
        std::erase_if(bad, [&](const auto& e) { return e.flat && group[e.group].slip; });
    }
    auto group = classify();
    own = site;
    Ids count(sites.size());
    for(int s : site)
        if(s >= 0) ++count[s];
    for(int i = 0; i < n; ++i)
        if(site[i] >= 0 && count[site[i]] != 1) own[i] = -1;
    inside.assign(n, 0);
    for(int i = 0; i < n; ++i) inside[i] = own[i] >= 0;
    for(auto& e : bad)
        if(!group[e.group].loop) inside[e.i] = 0;
}

// prepare() and periods() come first.
void Crystal::number()
{
    for(int turn = 0; turn < 3; ++turn) {
        if(turn) {
            graph = bonds(Tree(x, L), F);
            out.warnings.clear();
            periods();
        }
        if(out.sites < n / 1.5) throw std::runtime_error("Inconsistent crystal periods. Check the lattice and a0.");
        F = diag(L * (2 / a0)) * M.inv();
        Mat g = leastStrain(F, bcc);
        if(!out.certain) break;
        V scale{1 / g[0].norm(), 1 / g[1].norm(), 1 / g[2].norm()};
        for(V& p : x) p = p * scale;
        rest = rest * scale;
        L = L * scale;
        F = diag(scale) * F;
        if(std::max({std::abs(scale[0] - 1), std::abs(scale[1] - 1), std::abs(scale[2] - 1)}) < .03) break;
    }
    N = leastStrain(F, bcc);
    H = diag(L) * M.inv();
    Points incomplete;
    for(int i = 0; i < n; ++i)
        if(len(graph[i]) != nb) incomplete.push_back(x[i]);
    depth.assign(n, 1.);
    if(!incomplete.empty()) {
        Tree t(incomplete, L);
        for(int i = 0; i < n; ++i) depth[i] = t.distance(x[i]);
    }
    // Kruskal, preferring bonds furthest from damage and then lower misfit.
    struct Candidate {
        double cost;
        int i, j, k;
    };
    std::vector<Candidate> candidates;
    for(int i = 0; i < n; ++i)
        for(auto e : graph[i])
            if(i < e.j) candidates.push_back({-std::min(depth[i], depth[e.j]) + .001 * e.miss, i, e.j, e.k});
    std::sort(candidates.begin(), candidates.end(), [](auto a, auto b) { return std::tie(a.cost, a.i, a.j) < std::tie(b.cost, b.i, b.j); });
    Union parts(n);
    for(auto c : candidates)
        if(parts.join(c.i, c.j)) {
            for(auto& e : graph[c.i])
                if(e.j == c.j) e.tree = true;
            for(auto& e : graph[c.j])
                if(e.j == c.i) e.tree = true;
        }
    std::vector<Candidate>().swap(candidates);
    walk(*this, 0, true, inside, lab, image);
    minimize();
    V lo{}, hi{};
    for(int k = 0; k < 3; ++k)
        for(double q : M[k].v) {
            lo[k] += std::min(q, 0.);
            hi[k] += std::max(q, 0.);
        }
    for(double a = lo[0]; a <= hi[0]; ++a) {
        check();
        for(double b = lo[1]; b <= hi[1]; ++b)
            for(double c = lo[2]; c <= hi[2]; ++c) {
                V q{a, b, c};
                if(latticeVector(q, bcc) && home(q) == q) sites.push_back(q);
            }
    }
    if(len(sites) != out.sites) throw std::runtime_error("Inconsistent site count for the crystal periods.");
    site.assign(n, -1);
    for(int i = 0; i < n; ++i)
        if(inside[i]) site[i] = index(lab[i]);
    surfaces();
}

// A site follows a rigid shift in intact material, or a weighted local affine fit
// where the residual of the rigid model is more than twice as large.
struct Places {
    const Crystal& c;
    Points y, u;
    Tree tree;
    V shift{};
    explicit Places(const Crystal& crystal) : c(crystal), tree(build(), c.L)
    {
        for(int k = 0; k < 3; ++k) {
            Values values;
            for(V d : u) values.push_back(d[k]);
            shift[k] = median(std::move(values));
        }
    }
    const Points& build()
    {
        for(int i = 0; i < c.n; ++i)
            if(c.inside[i]) {
                V p = c.H * c.lab[i];
                y.push_back(p.wrap(c.L));
                u.push_back(c.x[i] + c.image[i] * c.L - p);
            }
        return y;
    }
    V operator()(int s) const
    {
        V p = c.H * c.sites[s];
        // Do not let ties on the outer shell flip the rigid/affine decision.
        // Use the whole shell for that comparison, and the nearest 64 atoms
        // (ordered by distance, then canonical index) for the weighted fit.
        Ids ids = tree.closest(p, 64);
        const int fitCount = len(ids);
        if(fitCount == 64) {
            double radius = (y[ids.back()] - p).delta(c.L).norm();
            for(int j : tree.near(p, radius + 1.e-10 * c.a0)) {
                if(std::abs((y[j] - p).delta(c.L).norm() - radius) < 1.e-10 * c.a0 && std::find(ids.begin(), ids.end(), j) == ids.end())
                    ids.push_back(j);
            }
        }
        Points d, v;
        for(int j : ids) {
            d.push_back((y[j] - p).delta(c.L));
            v.push_back(u[j]);
        }
        for(V b : c.slips) {
            V h = c.H * b, side = v[0];
            for(int q : {-1, 1, -2, 2, -3, 3}) {
                V t = p + h * q;
                int j = tree.closest(t, 1)[0];
                if((y[j] - t).delta(c.L).norm() < .1 * c.a0) {
                    side = u[j];
                    break;
                }
            }
            for(V& z : v) z += -h * std::nearbyint((z - side).dot(h) / h.norm2());
        }
        auto fit = [&](bool weighted) {
            // Solve the regularized normal equations for all three displacements.
            double A[4][4]{};
            V rhs[4]{};
            for(int i = 0; i < 4; ++i) A[i][i] = 1e-6;
            for(int k = 0; k < (weighted ? fitCount : len(d)); ++k) {
                double w = weighted ? std::exp(-4 * d[k].norm2() / std::max(d[fitCount - 1].norm2(), sq(c.a0))) + 1e-9 : 1.;
                double a[] = {1, d[k][0], d[k][1], d[k][2]};
                for(int i = 0; i < 4; ++i) {
                    for(int j = 0; j < 4; ++j) A[i][j] += w * a[i] * a[j];
                    rhs[i] += v[k] * (w * a[i]);
                }
            }
            for(int i = 0; i < 4; ++i) {
                double f = 1 / A[i][i];
                for(int j = i; j < 4; ++j) A[i][j] *= f;
                rhs[i] = rhs[i] * f;
                for(int k = 0; k < 4; ++k)
                    if(k != i) {
                        double m = A[k][i];
                        for(int j = i; j < 4; ++j) A[k][j] -= m * A[i][j];
                        rhs[k] += rhs[i] * (-m);
                    }
            }
            return std::pair{rhs[0], Mat{rhs[1], rhs[2], rhs[3]}.transpose()};
        };
        auto [base, g] = fit(false);
        Values rigid, bent;
        for(int i = 0; i < len(v); ++i) {
            rigid.push_back((v[i] - shift).norm());
            bent.push_back((v[i] - base - g * d[i]).norm());
        }
        return (p + (median(rigid) > 2 * median(bent) ? fit(true).first : shift)).wrap(c.L);
    }
};

Points Crystal::holes(const Tree& tree) const
{
    Points candidates;
    for(int i = 0; i < n; ++i)
        if(len(graph[i]) >= minBonds && len(graph[i]) < nb) {
            bool have[14]{};
            for(auto e : graph[i]) have[e.k] = true;
            for(int k = 0; k < nb; ++k)
                if(!have[k]) candidates.push_back((x[i] + F * ideal[k]).wrap(L));
        }
    Ids root = pieces(candidates, L, .25 * d1), count(root.size());
    Points sum(root.size()), result;
    for(int i = 0; i < len(root); ++i) {
        int j = root[i];
        ++count[j];
        sum[j] += (candidates[i] - candidates[j]).delta(L);
    }
    for(int i = 0; i < len(root); ++i)
        if(count[i]) {
            V p = (candidates[i] + sum[i] * (1. / count[i])).wrap(L);
            if(tree.distance(p) > .75 * d1) result.push_back(p);
        }
    return result;
}

void Crystal::halves(const Tree& tree, const Points& hole)
{
    half.assign(n, 0);
    sharp.assign(n, 0);
    Ids got(n), full;
    for(int i = 0; i < n; ++i) {
        got[i] = len(graph[i]);
        if(got[i] == nb) full.push_back(i);
    }
    Points all = x;
    for(V p : hole)
        if(tree.distance(p) > .525 * d1) {
            all.push_back(p);
            for(int j : tree.near(p, link)) ++got[j];
        }
    Tree complete(x, L, full), neighbors(all, L);
    double den = 0;
    for(V h : ideal) den += sq(h[0]);
    double radius = .95 * d1 * std::max({1., rest[0], rest[1], rest[2]});
    for(int i = 0; i < n; ++i)
        if(got[i] <= 1.25 * nb) {
            if(i % 512 == 0) check();
            for(int j : tree.near(x[i], radius)) {
                if(j <= i || got[i] + got[j] > 1.25 * nb) continue;
                V gap = step(i, j);
                if(std::min(gap.norm(), (gap / rest).norm()) >= .95 * d1) continue;
                V center = (x[i] + gap * .5).wrap(L);
                Mat g;
                auto ids = complete.closest(center, 4);
                for(int a : ids)
                    for(auto e : graph[a]) g += outer(step(a, e.j), ideal[e.k]);
                g = g * (1 / (den * len(ids)));
                Points d;
                for(int a : neighbors.near(center, 1.5 * link / 1.2))
                    if(a != i && a != j) d.push_back((all[a] - center).delta(L));
                auto m = match(d, ideal, g, .4 * d1);
                int count = 0;
                Mat fit;
                V mean{};
                for(int k = 0; k < nb; ++k)
                    if(m.to[k] >= 0) {
                        ++count;
                        fit += outer(d[m.to[k]], ideal[k]);
                        mean += d[m.to[k]];
                    }
                if(count >= .7 * nb) half[i] = half[j] = 1;
                if(count == nb) {
                    double error = 0;
                    for(int k = 0; k < nb; ++k) error += (d[m.to[k]] - mean * (1. / nb) - (fit * ideal[k]) * (1 / den)).norm2();
                    if(error <= sq(.15 * d1) * (nb - 4)) sharp[i] = sharp[j] = 1;
                }
            }
        }
}

// Missing directions in the best local shell, including mirrored {111} FCC layers.
Points Crystal::missing(int i, const Tree& tree) const
{
    Match start;
    Points bonded;
    for(auto e : graph[i]) {
        start.to[e.k] = len(bonded);
        bonded.push_back(step(i, e.j));
    }
    Mat initial;
    if(!fitGradient(B, bonded, start, .5, initial)) return {};
    Mat best = initial;
    Points basis = B;
    bool changed = false;
    for(int k = 0; k < 3; ++k) changed |= N[k] != F[k];
    if(!bcc || changed) {
        std::vector<Points> shells{B};
        if(!bcc)
            for(V normal : Points{{1, 1, 1}, {1, 1, -1}, {1, -1, 1}, {-1, 1, 1}})
                for(int sign : {1, -1}) {
                    Points shell;
                    for(V a : B)
                        if(a.dot(normal) * sign <= 0) shell.push_back(a);
                    for(V a : B)
                        if(a.dot(normal) * sign < 0) shell.push_back(a - normal * (2. / 3 * a.dot(normal)));
                    shells.push_back(std::move(shell));
                }
        Points d;
        for(int j : tree.near(x[i], 1.5 * d1))
            if(i != j) d.push_back(step(i, j));
        Mat U = F.inv() * N;
        double least = inf, tol = matchTolerance * d1;
        for(int z = 0; z < len(shells); ++z) {
            auto& v = shells[z];
            for(auto& q : v) q = U * q;
            Mat g = initial;
            Match m;
            bool good = false;
            for(int t = 0; t < 3; ++t) {
                m = match(d, v, g, tol);
                good = fitGradient(v, d, m, .5, g);
            }
            if(!good) continue;
            double cost = 0;
            for(int k = 0; k < nb; ++k) cost += sq(std::min(m.miss[k], tol));
            if(cost < least - 1e-9) {
                least = cost - (z ? 0 : sq(tol));
                if(z || changed) {
                    best = g;
                    basis = v;
                    start = m;
                }
            }
        }
    }
    Points targets;
    for(int k = 0; k < nb; ++k)
        if(start.to[k] < 0) targets.push_back(x[i] + best * basis[k]);
    return targets;
}

// Volume that an atom at c would have, up to d1 from it, over that of an atom of the crystal.
double Crystal::room(V c, const Tree& tree) const
{
    static const Points rays = [] {
        Points u;
        for(int i = 0; i < 200; ++i) {
            double z = 1 - (2. * i + 1) / 200, angle = pi * (1 + std::sqrt(5.)) * i, r = std::sqrt(1 - z * z);
            u.push_back({r * std::cos(angle), r * std::sin(angle), z});
        }
        return u;
    }();
    Points wall;
    for(int i : tree.closest(c, 48)) {
        V d = (x[i] - c).delta(L);
        if(d.norm2() > 0) wall.push_back(d * (2 / d.norm2()));
    }
    double sum = 0;
    for(V ray : rays) {
        double r = 1 / d1;
        for(V w : wall) r = std::max(r, w.dot(ray));
        sum += 1 / (r * r * r);
    }
    return sum * 4 * pi * (bcc ? 2 : 4) / (3 * 200 * a0 * a0 * a0);
}

std::vector<Crystal::Vote> Crystal::empty(const Points& p, const Tree& tree) const
{
    std::vector<Vote> result;
    if(p.empty()) return result;
    std::map<int, Points> predictions;
    Points centers;
    for(V start : p) {
        check();
        V c = start;
        int votes = 0;
        double value = 0;
        for(double close : {.55, .35}) {
            int count = 0, lack = 0;
            V total{};
            for(int i : tree.near(c, link))
                if(!sharp[i]) {
                    ++count;
                    auto [it, added] = predictions.try_emplace(i);
                    if(added) it->second = missing(i, tree);
                    double best = sq(close * d1);
                    V shift{};
                    for(V q : it->second) {
                        V d = (q - c).delta(L);
                        if(d.norm2() < best) {
                            best = d.norm2();
                            shift = d;
                        }
                    }
                    if(best < sq(close * d1)) {
                        ++lack;
                        total += shift;
                    }
                }
            if(close == .55) {
                votes = lack;
                c = (c + total * (1. / std::max(1, lack))).wrap(L);
            }
            else
                value = (lack + 1.) / (count + 1.);
        }
        result.push_back({value + .5 * std::min(room(c, tree), 2.), c, votes});
        centers.push_back(c);
    }
    Tree candidates(centers, L);
    for(int i = 0; i < len(p); ++i)
        for(int j : candidates.near(centers[i], .5 * d1))
            if(i < j) {
                bool first = (centers[i] - p[i]).delta(L).norm2() > (centers[j] - p[j]).delta(L).norm2();
                result[first ? i : j].value = 0;
            }
    return result;
}

// The numbered atoms around a group of holes, for the local mode. Nothing in it is periodic.
struct Patch {
    struct Bond {
        int i, j, k;
        double miss;
    };
    const Crystal& c;
    const Points& x;
    V big;
    Tree tree;
    std::vector<Bond> links;
    Points lab, at;    // Numbers (half cells) and positions of the atoms that the fits use.
    Points numbers;    // Numbers of all the atoms of the largest connected piece.

    Patch(const Crystal& crystal, const Points& atoms, const Points& holes) : c(crystal), x(atoms), big(crystal.L * 10.), tree(atoms, big)
    {
        links = bonds(identity);
        int pairs = -len(x);
        for(V p : x) pairs += len(tree.near(p, c.link));
        if(len(links) < .8 * std::max(pairs, 1)) {
            auto turned = bonds(c.orientation(x, holes));
            if(len(turned) > len(links)) links = std::move(turned);
        }
        number();
    }

    // Every atom looks for its ideal neighbors with its own gradient, fitted to those that it finds.
    std::vector<Bond> bonds(Mat initial) const
    {
        const int n = len(x), nb = c.nb;
        const double tol = matchTolerance * c.d1;
        std::vector<Mat> F(n, initial);
        std::vector<std::array<int, 14>> to(n);
        std::vector<std::array<double, 14>> miss(n);
        for(int turn = 0;; ++turn) {
            for(int i = 0; i < n; ++i)
                for(int k = 0; k < nb; ++k) {
                    V p = x[i] + F[i] * c.ideal[k];
                    int j = tree.closest(p, 1)[0];
                    miss[i][k] = (x[j] - p).norm();
                    to[i][k] = miss[i][k] < tol ? j : -1;
                }
            if(turn == 2) break;
            std::vector<Mat> G(n, initial);
            Mask good(n);
            for(int i = 0; i < n; ++i) {
                Mat p, q;
                int count = 0;
                for(int k = 0; k < nb; ++k)
                    if(to[i][k] >= 0) {
                        ++count;
                        p += outer(c.ideal[k], c.ideal[k]);
                        q += outer(x[to[i][k]] - x[i], c.ideal[k]);
                    }
                good[i] = count >= minBonds && p.det() > .05 * std::pow(c.a0, 6);
                if(good[i]) G[i] = q * p.inv();
            }
            for(int i = 0; i < n; ++i)
                if(!good[i]) {
                    Mat sum;
                    int count = 0;
                    for(int k = 0; k < nb; ++k)
                        if(to[i][k] >= 0 && good[to[i][k]]) {
                            sum += G[to[i][k]];
                            ++count;
                        }
                    if(count) G[i] = sum * (1. / count);
                }
            F = std::move(G);
        }
        std::vector<Bond> result;
        for(int i = 0; i < n; ++i)
            for(int k = 0; k < nb; ++k)
                if(int j = to[i][k]; j >= 0 && to[j][nb - 1 - k] == i) result.push_back({i, j, k, miss[i][k]});
        return result;
    }

    // Numbers of the largest connected piece, along the tree of the bonds that fit best.
    void number()
    {
        const int n = len(x);
        Ids order = range(len(links)), degree(n), size(n);
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return links[a].miss < links[b].miss; });
        Union parts(n);
        std::vector<std::vector<std::pair<int, V>>> next(n);
        for(auto& e : links) ++degree[e.i];
        for(int a : order) {
            auto& e = links[a];
            if(!parts.join(e.i, e.j)) continue;
            next[e.i].emplace_back(e.j, c.B[e.k]);
            next[e.j].emplace_back(e.i, -c.B[e.k]);
        }
        for(int i = 0; i < n; ++i) ++size[parts.root(i)];
        const int root = int(std::max_element(size.begin(), size.end()) - size.begin());
        Mask seen(n);
        Points value(n);
        Ids queue{root};
        seen[root] = 1;
        for(int t = 0; t < len(queue); ++t)
            for(auto& [j, v] : next[queue[t]])
                if(!seen[j]) {
                    seen[j] = 1;
                    value[j] = value[queue[t]] + v;
                    queue.push_back(j);
                }
        const auto firm = std::count_if(queue.begin(), queue.end(), [&](int i) { return degree[i] >= minBonds; });
        for(int i : queue) {
            numbers.push_back(value[i]);
            if(firm >= 64 && degree[i] < minBonds) continue;
            lab.push_back(value[i]);
            at.push_back(x[i]);
        }
    }

    // Lattice points in the ball of the numbered atoms. Outside it nothing fixes the position of a site.
    Points candidates() const
    {
        V lo = numbers.front(), hi = lo;
        for(V q : numbers)
            for(int k = 0; k < 3; ++k) {
                lo[k] = std::min(lo[k], q[k]);
                hi[k] = std::max(hi[k], q[k]);
            }
        V mid = (lo + hi) * .5;
        double reach = 0;
        for(V q : numbers) reach = std::max(reach, (q - mid).norm2());
        Points sites;
        for(double a = lo[0]; a <= hi[0]; ++a)
            for(double b = lo[1]; b <= hi[1]; ++b)
                for(double d = lo[2]; d <= hi[2]; ++d) {
                    V q{a, b, d};
                    if(latticeVector(q, c.bcc) && (q - mid).norm2() <= reach + 1e-9) sites.push_back(q);
                }
        return sites;
    }

    // Weighted affine fit to the 64 closest numbered atoms of each site.
    Points flexible(const Points& want) const
    {
        Points u, sites;
        for(V q : lab) u.push_back(q * (.5 * c.a0));
        Tree near(u, big);
        for(V q : want) {
            V v = q * (.5 * c.a0);
            Ids ids = near.closest(v, 64);
            const double h = std::max((u[ids.back()] - v).norm(), c.a0) / 2;
            double s = 1e-6;
            V b{}, value{};
            Mat C = identity * 1e-6, R;
            for(int j : ids) {
                V p = u[j] - v, d = at[j] - u[j];
                double w = std::exp(-p.norm2() / (h * h)) + 1e-9;
                s += w;
                b += p * w;
                value += d * w;
                C += outer(p, p) * w;
                R += outer(d, p) * w;
            }
            V g = C.adj() * b * (1 / C.det());  // Always positive, but below the limit of inv() for a lone atom.
            sites.push_back(v + (value - R * g) * (1 / (s - b.dot(g))));
        }
        return sites;
    }

    // One affine fit for the whole patch, or the flexible one where it leaves clearly smaller residuals.
    Points positions(const Points& want) const
    {
        V u0{}, x0{};
        for(int i = 0; i < len(lab); ++i) {
            u0 += lab[i];
            x0 += at[i];
        }
        u0 = u0 * (1. / len(lab));
        x0 = x0 * (1. / len(lab));
        Mat p, q;
        for(int i = 0; i < len(lab); ++i) {
            p += outer(lab[i] - u0, lab[i] - u0);
            q += outer(at[i] - x0, lab[i] - u0);
        }
        if(!(p.det() > 1e-6)) return flexible(want);  // Atoms in a plane fix no affine map.
        const Mat G = q * p.inv();
        auto stiff = [&](V s) { return x0 + G * (s - u0); };
        auto own = flexible(lab);
        Values one, many;
        for(int i = 0; i < len(lab); ++i) {
            one.push_back((at[i] - stiff(lab[i])).norm());
            many.push_back((at[i] - own[i]).norm());
        }
        if(median(one) > 1.5 * median(many)) return flexible(want);
        Points sites;
        for(V s : want) sites.push_back(stiff(s));
        return sites;
    }
};

// Empty sites near every group of holes, each group with its own numbered patch.
Points Crystal::patchSites(const Tree& tree, Points centers) const
{
    std::sort(centers.begin(), centers.end());
    Ids label = pieces(centers, L, d1 + .5);
    std::map<int, Points> groups;
    for(int i = 0; i < len(centers); ++i) groups[label[i]].push_back(centers[i]);
    Points found;
    for(auto& entry : groups) {
        check();
        auto& group = entry.second;
        V mid{};
        const V first = group.front();
        for(V& p : group) {
            p = first + (p - first).delta(L);
            mid += p;
        }
        mid = mid * (1. / len(group));
        double radius = 0;
        for(V p : group) radius = std::max(radius, (p - mid).norm());
        Points atoms;
        for(int i : tree.near(mid, radius + 6)) atoms.push_back(mid + (x[i] - mid).delta(L));
        if(atoms.empty()) throw std::runtime_error("No atoms near a Delaunay void.");
        const Patch patch(*this, atoms, group);
        const Points sites = patch.positions(patch.candidates());
        const V big = L * 10.;
        Tree lattice(sites, big), holes(group, big);
        Mask taken(sites.size());
        for(V p : atoms) taken[lattice.closest(p, 1)[0]] = 1;
        for(int s = 0; s < len(sites); ++s)
            if(!taken[s] && holes.distance(sites[s]) < a0 + .45) found.push_back(sites[s].wrap(L));
    }
    // Neighboring groups repeat sites.
    Tree all(found, L);
    Mask dead(found.size());
    Points result;
    for(int i = 0; i < len(found); ++i) {
        if(dead[i]) continue;
        result.push_back(found[i]);
        for(int j : all.near(found[i], 2)) dead[j] = 1;
    }
    return result;
}

// Vacancies without numbering the crystal as a whole, for one that flowed. It needs prepare() on the crystal scaled
// to a0 with its cube axes along the box. In a crystal that is only very hot it misses most vacancies.
void Crystal::local(const Points& centers)
{
    F = N = identity;
    sharp.assign(n, 0);
    const Tree tree(x, L);
    Points p = patchSites(tree, centers);
    const int patches = len(p);
    {
        const Points known = p;
        const Tree sites(known, L);
        for(V q : holes(tree))
            if(sites.distance(q) > .7 * d1) p.push_back(q);
    }
    const auto votes = empty(p, tree);
    // Published where the lattice puts them, not where the votes move them. The room is that of this place too.
    for(int i = 0; i < len(p); ++i)
        if(votes[i].value >= sound)
            out.vacancies.push_back(p[i]);
        else if(i < patches && room(p[i], tree) >= .7 && tree.distance(p[i]) >= .6 * d1)
            out.doubtful.push_back(p[i]);
    out.contested.assign(out.vacancies.size(), 0);
}

// Sparse minimum-cost matching. Each augmentation finds the cheapest alternating
// path to a free column, including a private dummy column for an unfilled row.
struct Assignment {
    std::vector<std::vector<std::pair<int, double>>> edges;
    int cols;
    Assignment(int n, int m) : edges(n), cols(m) {}
    void add(int i, int j, double cost) { edges[i].emplace_back(j, cost); }
    Ids solve(double dummy, Check check)
    {
        int n = len(edges), m = cols + n;
        Ids of(n, -1), owner(m, -1), from(m), stamp(m, -1);
        Values distance(m), cost(n), edge(m);
        Mask queued(n);
        for(int row = 0; row < n; ++row) {
            if(row % 256 == 0) check();
            edges[row].emplace_back(cols + row, dummy);
            Ids queue{row};
            int best = -1;
            for(int t = 0; t < len(queue); ++t) {
                if(t % 4096 == 4095) check();
                int i = queue[t];
                queued[i] = 0;
                double base = of[i] < 0 ? 0 : distance[of[i]] - cost[i];
                for(auto [j, w] : edges[i]) {
                    if(of[i] == j || (stamp[j] == row && distance[j] <= base + w + 1e-12)) continue;
                    stamp[j] = row;
                    distance[j] = base + w;
                    from[j] = i;
                    edge[j] = w;
                    if(owner[j] < 0) {
                        if(best < 0 || distance[j] < distance[best]) best = j;
                    }
                    else if(!queued[owner[j]]) {
                        queued[owner[j]] = 1;
                        queue.push_back(owner[j]);
                    }
                }
            }
            while(best >= 0) {
                int i = from[best];
                owner[best] = i;
                cost[i] = edge[best];
                std::swap(of[i], best);
            }
        }
        for(int& j : of)
            if(j >= cols) j = -1;
        return of;
    }
};

void Crystal::fill(const Tree& tree, int layers, int focus)
{
    Places place(*this);
    const double reach = (bcc ? .70 : .76) * d1, tol = .3 * d1;
    Mask wanted(sites.size(), 1);
    for(int s : own)
        if(s >= 0) wanted[s] = 0;
    Points hole;
    for(int s = 0; s < len(sites); ++s)
        if(wanted[s]) {
            check();
            hole.push_back(place(s));
        }
    Points predicted = holes(tree);
    halves(tree, hole);
    auto sure = empty(predicted, tree);
    Mask nearby(n);
    auto include = [&](V p) {
        for(int j : tree.near(p, around * d1)) nearby[j] = 1;
    };
    for(V p : hole) include(p);
    for(int i = 0; i < n; ++i)
        if(own[i] < 0) include(x[i]);
    for(int j = 0; j < len(predicted); ++j)
        if(sure[j].value >= clearSite) include(predicted[j]);
    Ids atoms, local(sites.size(), -1);
    for(int i = 0; i < n; ++i)
        if(nearby[i]) {
            atoms.push_back(i);
            if(own[i] >= 0) wanted[own[i]] = 1;
        }
    Points p, query;
    Ids rows;
    for(int s = 0; s < len(sites); ++s)
        if(wanted[s]) {
            check();
            local[s] = len(p);
            p.push_back(place(s));
            if(tree.distance(p.back()) > tol) {
                rows.push_back(len(p) - 1);
                query.push_back(p.back());
            }
        }
    auto votes = empty(query, tree);
    Values value(p.size());
    for(int a = 0; a < len(rows); ++a) value[rows[a]] = votes[a].value;
    Points at = p;
    Tree siteTree(p, L);
    Assignment fill(len(p), len(atoms));
    Mask close(p.size());
    for(int j = 0; j < len(atoms); ++j) {
        int i = atoms[j], mine = own[i] < 0 ? -1 : local[own[i]];
        auto allowed = [&](int r) { return value[r] < clearSite || len(graph[i]) < minBonds; };
        double limit = half[i] ? siteTree.distance(x[i]) + tol : inf;
        for(int r : siteTree.near(x[i], reach))
            if(allowed(r)) {
                double d = (p[r] - x[i]).delta(L).norm();
                if(d >= limit) continue;
                fill.add(r, j, sq(d) + 1);
                close[r] = 1;
                if(r == mine) mine = -1;
            }
        if(mine >= 0 && allowed(mine)) fill.add(mine, j, sq(reach) + 1);
    }
    auto of = fill.solve((sq(reach) + 1) * (len(p) + 1) + 1, check);
    for(int a = 0; a < len(rows); ++a) {
        int i = rows[a];
        if(value[i] < sound) continue;
        at[i] = votes[a].pos;
        if((at[i] - p[i]).delta(L).norm() > .4 * d1 && (votes[a].count >= 2 || tree.distance(p[i]) <= .75 * d1)) p[i] = at[i];
    }

    // Reconcile sound missing-neighbor predictions with weak or misplaced sites.
    Points good;
    Ids weak;
    for(int r = 0; r < len(p); ++r)
        if(of[r] < 0) {
            if(value[r] >= sound)
                good.push_back(at[r]);
            else
                weak.push_back(r);
        }
    Tree known(good, L), proposals(predicted, L);
    Mask eligible(predicted.size());
    for(int j = 0; j < len(predicted); ++j) eligible[j] = sure[j].value >= sound && known.distance(predicted[j]) > .7 * d1;
    Assignment relocate(len(weak), len(predicted));
    for(int r = 0; r < len(weak); ++r)
        for(int j : proposals.near(p[weak[r]], 1.5 * d1))
            if(eligible[j]) relocate.add(r, j, (p[weak[r]] - predicted[j]).delta(L).norm2());
    auto nearest = relocate.solve(sq(1.5 * d1), check);
    auto replace = [&](int r, int j) {
        p[r] = at[r] = predicted[j];
        value[r] = sure[j].value;
        of[r] = -1;
        eligible[j] = 0;
    };
    for(int r = 0; r < len(weak); ++r)
        if(nearest[r] >= 0) replace(weak[r], nearest[r]);
    for(int j = 0; j < len(predicted); ++j)
        if(eligible[j] && sure[j].value >= clearSite) {
            int best = -1;
            double cost = inf;
            for(int r = 0; r < len(p); ++r)
                if(of[r] >= 0) {
                    double d = (p[r] - predicted[j]).delta(L).norm2();
                    if(d < cost) {
                        cost = d;
                        best = r;
                    }
                }
            if(best < 0) throw std::runtime_error("No occupied site for a missing-neighbor prediction.");
            replace(best, j);
        }

    Ids vacant, spare, assignment(p.size(), -1);
    Mask taken(n);
    Points v, occupied, away, far;
    for(int r = 0; r < len(p); ++r) {
        if(of[r] < 0) {
            vacant.push_back(r);
            v.push_back(p[r]);
            continue;
        }
        int i = atoms[of[r]];
        assignment[r] = i;
        taken[i] = 1;
        occupied.push_back(p[r]);
        double d = (p[r] - x[i]).delta(L).norm();
        if(own[i] < 0 || d > tol) away.push_back(x[i]);
        if(d > .5 * d1 && value[r] >= sound) far.push_back(p[r]);
    }
    Points every = v;
    for(int i : atoms)
        if(!taken[i]) {
            spare.push_back(i);
            every.push_back(x[i]);
        }
    every.insert(every.end(), away.begin(), away.end());
    int nv = len(v), ns = len(spare);
    Ids zone = pieces(every, L, link), wide = pieces(every, L, around * d1);
    Tree occupiedTree(occupied, L);
    Mask removed(nv), paired(ns);
    Values shared(ns, inf);
    for(int j = 0; j < ns; ++j)
        if(sharp[spare[j]]) shared[j] = occupiedTree.distance(x[spare[j]]) + tol;
    Points met;
    std::set<int> disorder;
    for(int round = 0; round < 2; ++round) {
        Assignment pairs(nv, ns);
        for(int i = 0; i < nv; ++i)
            if(!removed[i]) {
                check();
                int r = vacant[i];
                for(int j = 0; j < ns; ++j)
                    if(!paired[j]) {
                        double d = (at[r] - x[spare[j]]).delta(L).norm();
                        if(!round && value[r] < sound && !sharp[spare[j]] && wide[i] == wide[nv + j]) pairs.add(i, j, value[r] + 1e-6 * d);
                        if(round && value[r] < 1.55 && d < std::min(.87 * d1, shared[j])) pairs.add(i, j, d);
                    }
            }
        auto match = pairs.solve(1e6, check);
        for(int i = 0; i < nv; ++i)
            if(match[i] >= 0) {
                paired[match[i]] = 1;
                removed[i] = 1;
                if(!round) {
                    disorder.insert(zone[i]);
                    ++out.dropped;
                }
                else
                    met.push_back(v[i]);
            }
    }

    // Count recombined interstitials only once per connected component.
    Points group = v;
    for(int j : spare) group.push_back(x[j]);
    for(int i = 0; i < n; ++i)
        if(half[i]) group.push_back(x[i]);
    auto component = pieces(group, L, link);
    std::set<int> seen;
    for(int j = nv; j < nv + ns; ++j) seen.insert(component[j]);
    for(int j = nv + ns; j < len(group); ++j)
        if(seen.insert(component[j]).second) met.push_back(group[j]);
    out.recombined = len(met);
    auto warn = [&](const std::string& text, V q) {
        q = q / rest;
        out.warnings.push_back(text + " (" + std::to_string(q[0]) + ", " + std::to_string(q[1]) + ", " + std::to_string(q[2]) + ")");
    };
    for(int z : disorder) warn("Removed vacancy and extra atom pairs in a disordered zone near", every[z]);
    for(V q : met) warn("Recombined interstitial near", q);
    Ids extra;
    for(int j = 0; j < ns; ++j)
        if(!paired[j]) extra.push_back(spare[j]);
    out.extra = len(extra);
    for(int i = 0; i < nv; ++i)
        if(!removed[i]) {
            int r = vacant[i];
            out.vacancies.push_back(v[i]);
            out.contested.push_back(close[r]);
            for(int j = 0; j < ns; ++j)
                if(!paired[j] && value[r] >= sound && (at[r] - x[spare[j]]).delta(L).norm() < std::min(1.5 * d1, shared[j])) {
                    warn("An extra atom is close to the vacancy at", v[i]);
                    break;
                }
            if(tree.distance(v[i]) < .4 * d1) warn("Atom on vacancy at", v[i]);
        }
    Tree vacancies(v, L), merged(met, L);
    for(int i = 0; i < len(predicted); ++i)
        if(sure[i].value >= 1.2 && vacancies.distance(predicted[i]) > .7 * d1) warn("Unassigned empty place at", predicted[i]);
    for(V q : far)
        if(merged.distance(q) > around * d1) warn("Distant atom assigned to site at", q);
    if(len(out.vacancies) - out.extra != out.sites - n) throw std::runtime_error("Inconsistent vacancy balance.");
    if(layers) view(layers, focus, extra, p, assignment);
}

void Crystal::view(int layers, int focus, const Ids& extra, const Points& p, const Ids& assignment)
{
    out.focus = out.vacancies.empty() ? 0 : std::clamp(focus, 1, len(out.vacancies));
    V center = out.focus ? out.vacancies[out.focus - 1] : extra.empty() ? L * .5 : x[extra[0]];
    Ids local(n, -1);
    for(int i = 0; i < n; ++i)
        if((x[i] - center).delta(L).norm() <= 1.5 * a0) {
            local[i] = len(out.nodes);
            bool spare = std::binary_search(extra.begin(), extra.end(), i);
            out.nodes.push_back({x[i], spare ? 3 : 0, len(graph[i]), site[i] + 1});
        }
    auto marker = [&](int i, V q, int role) {
        if(role == 1 || (q - x[i]).delta(L).norm() > 1e-6 * a0) out.links.push_back({local[i], len(out.nodes), role});
        out.nodes.push_back({q, role, -1, 0});
    };
    for(int i = 0; i < n; ++i)
        if(local[i] >= 0) {
            bool have[14]{};
            for(auto e : graph[i]) {
                have[e.k] = true;
                if((layers & 1) && i < e.j && local[e.j] >= 0) out.links.push_back({local[i], local[e.j], e.tree && site[i] >= 0 ? 3 : 0});
            }
            if((layers & 2) && len(graph[i]) >= minBonds)
                for(int k = 0; k < nb; ++k)
                    if(!have[k]) marker(i, x[i] + F * ideal[k], 1);
        }
    if(layers & 4)
        for(int r = 0; r < len(p); ++r)
            if(assignment[r] >= 0 && local[assignment[r]] >= 0) marker(assignment[r], p[r], 2);
}

}  // namespace

Result analyse(Points x, V box, double a0, bool bcc, int layers, int focus, const Holes& holes, Check check)
{
    if(x.size() > size_t(std::numeric_limits<int>::max() / 14) || x.size() <= size_t(bcc ? 14 : 12))
        throw std::runtime_error("Unsupported number of atoms.");
    for(V& p : x) {
        if(!std::isfinite(p.norm2())) throw std::runtime_error("Atomic positions must be finite.");
        p = p.wrap(box);
    }
    // Use the same sample and summation order even if the trajectory reorders atoms.
    std::sort(x.begin(), x.end());
    const int n = len(x);
    auto crystal = [&](V scale) {
        const V L = box * scale;
        if(std::min({L[0], L[1], L[2]}) <= 3 * a0 * (bcc ? 1 : std::sqrt(.5)))
            throw std::runtime_error("The box is too small to distinguish periodic neighbors.");
        Points scaled = x;
        for(V& p : scaled) p = (p * scale).wrap(L);
        Crystal c(std::move(scaled), L, a0, bcc, check);
        c.prepare();
        c.out.scale = scale;
        return c;
    };
    const V one{1, 1, 1};
    V scale = one;
    bool aligned = latticeScale(x, a0, check, scale);
    if(!aligned) scale = one;
    std::optional<Crystal> c(crystal(scale));
    if(aligned && !c->alongAxes()) {
        aligned = false;
        scale = one;
        c.emplace(crystal(scale));
    }
    c->periods();
    const double support = c->out.support;

    // Most walks around the box agree: number the whole crystal. Fewer do not prove that it flowed, because heat makes
    // walks go wrong, more the longer they are. Then the whole crystal is numbered if a second count of its sites
    // agrees, by the volume (certain) or by the {200} planes, and kept if few pairs had to be taken out.
    bool whole = support > .5, numbered = false, memory = true;
    auto number = [&] {
        c->number();
        c->fill(Tree(c->x, c->L), layers, focus);
        numbered = true;
    };
    if(!whole) {
        double planes = bcc ? 2 : 4;
        for(int k = 0; k < 3; ++k) {
            const double cells = c->L[k] / a0;
            planes *= std::abs(cells - std::nearbyint(cells)) < .1 ? std::nearbyint(cells) : 0;
        }
        const bool same = aligned && planes == c->out.sites;
        if(c->out.certain || same) {
            try {
                number();
                whole = c->out.dropped <= 1e-3 * n && (c->out.certain || (same && planes == c->out.sites));
            }
            catch(const std::bad_alloc&) {
                memory = false;
            }
            // Numbering changed the crystal.
            if(!whole) {
                c.reset();
                c.emplace(crystal(scale));
            }
        }
    }
    if(whole) {
        if(!numbered) number();
        if(!aligned)
            c->out.warnings.emplace_back("The cube axes of the crystal are not those of the box, or are not seen: strain was not undone before counting.");
    }
    else {
        if(!aligned)
            throw std::runtime_error("The cube axes of the crystal are not those of the box, or are not seen, and it is slipped or very disordered.");
        if(!holes) throw std::runtime_error("The crystal is slipped or very disordered and no Delaunay holes were given.");
        const auto full = std::count_if(c->graph.begin(), c->graph.end(), [&](auto& a) { return len(a) == c->nb; });
        c->out = {};
        c->out.scale = scale;
        c->out.mode = Mode::Local;
        c->local(holes(c->x, c->L));
        auto percent = [](double q) { return std::to_string(std::lround(100 * q)) + "%"; };
        c->out.warnings.push_back("The count is an estimate, not a balance of sites and atoms: the crystal is slipped or very disordered (only " +
                                  percent(support) + " of the walks around the box agree). If it did not flow and is only near melting, most vacancies can be missing.");
        if(full < .5 * n)
            c->out.warnings.push_back("Only " + percent(double(full) / n) + " of the atoms have all their neighbors: the local mode was never tested on so much disorder.");
        if(!memory) c->out.warnings.emplace_back("Numbering the whole crystal needs more memory than there is.");
    }
    auto& out = c->out;
    out.support = support;
    out.aligned = aligned;
    for(auto* points : {&out.vacancies, &out.doubtful})
        for(V& p : *points) p = (p / c->rest / scale).wrap(box);
    for(auto& node : out.nodes) node.position = (node.position / c->rest / scale).wrap(box);
    return std::move(out);
}

int matches(const Points& a, const Points& b, V box, Check check)
{
    Tree tree(b, box);
    Assignment matcher(len(a), len(b));
    for(int i = 0; i < len(a); ++i)
        for(int j : tree.near(a[i], 1.2))
            if((a[i] - b[j]).delta(box).norm() < 1.2) matcher.add(i, j, 0);
    auto pairs = matcher.solve(1, check);
    return int(std::count_if(pairs.begin(), pairs.end(), [](int j) { return j >= 0; }));
}

// Independent local lattice fit of the ML-VAC Delaunay verifier. Its distance
// cutoffs are in angstroms, unlike Kink's classic mode.
Points fitVoids(const Points& x, V box, Points centers, double a0, bool bcc, bool& torn, Check check)
{
    const double reach = a0 * std::sqrt(bcc ? .75 : .5) + .5;
    torn = false;
    std::sort(centers.begin(), centers.end());
    auto label = pieces(centers, box, reach);
    std::map<int, Points> groups;
    for(int i = 0; i < len(centers); ++i) groups[label[i]].push_back(centers[i]);
    Tree tree(x, box);
    auto basis = bcc ? Points{{}, {.5, .5, .5}} : Points{{}, {.5, .5, 0}, {.5, 0, .5}, {0, .5, .5}};
    auto nearest = [&](V p) {
        V best{};
        double cost = inf;
        for(V b : basis) {
            V g = b + (p - b).round();
            if((p - g).norm2() < cost) {
                cost = (p - g).norm2();
                best = g;
            }
        }
        return best;
    };
    Points output;
    for(auto& entry : groups) {
        check();
        auto& group = entry.second;
        V mid{};
        for(V& p : group) {
            p = group.front() + (p - group.front()).delta(box);
            mid += p;
        }
        mid = mid * (1. / len(group));
        double radius = 0;
        for(V p : group) radius = std::max(radius, (p - mid).norm());
        if(!torn && radius > std::min({box[0], box[1], box[2]}) / 4) {
            Tree linked(group, box);
            for(V p : group)
                for(int j : linked.near(p, reach))
                    for(int k = 0; k < 3; ++k) torn |= std::abs(p[k] - group[j][k]) > box[k] / 2;
        }
        Points local;
        V shift{};
        double shortest = inf;
        for(int i : tree.near(mid, radius + 6)) {
            V p = mid + (x[i] - mid).delta(box);
            local.push_back(p);
            if((p - mid).norm2() < shortest) {
                shift = p;
                shortest = (p - mid).norm2();
            }
        }
        if(local.empty()) throw std::runtime_error("No atoms near a Delaunay void.");
        for(int j = 0; j < 5; ++j) {
            V sum{};
            for(V p : local) sum += p - shift - nearest((p - shift) * (1 / a0)) * a0;
            shift += sum * (1. / len(local));
        }
        std::set<V> occupied, candidates;
        for(V p : local) occupied.insert(nearest((p - shift) * (1 / a0)));
        auto offsets = cube(int(std::ceil((a0 + .45) / a0)) + 1);
        for(V p : group)
            for(V delta : offsets)
                for(V b : basis) {
                    V q = ((p - shift) * (1 / a0)).round() + delta + b;
                    if((q * a0 + shift - p).norm() < a0 + .45 && !occupied.contains(q)) candidates.insert(q);
                }
        for(V q : candidates) {
            V p = (shift + q * a0).wrap(box);
            if(std::none_of(output.begin(), output.end(), [&](V a) { return (a - p).delta(box).norm() <= 2; })) output.push_back(p);
        }
    }
    return output;
}
}  // namespace Kink::MLVac
