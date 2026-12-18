#include "av1_inter.hpp"
#include "av1_obu.hpp"
#include <algorithm>
#include <bit>
#include <type_traits>
namespace cpv {
namespace {
using Bytes = std::span<const std::uint8_t>;
void require(bool ok, const char *message) {
    if (!ok)
        throw Av1FrameUnsupported(message);
}
struct Bits {
    Bytes b;
    size_t offset{};
    unsigned read(unsigned n = 1) {
        require(n <= 16 && offset + n <= b.size() * 8, "AV1 truncated prediction header");
        unsigned x = 0;
        while (n--) {
            x = 2 * x + ((b[offset / 8] >> (7 - offset % 8)) & 1);
            ++offset;
        }
        return x;
    }
};
// AV1 sections 7.20 and 9.3. Only probability arrays are saved. The
// adaptation count after each terminal 32768 is reset for a new frame.
template <class Bank> void reset_counts(Bank &bank) {
    static_assert(std::is_trivially_copyable_v<Bank> && sizeof(Bank) % 2 == 0);
    auto words = std::bit_cast<std::array<std::uint16_t, sizeof(Bank) / 2>>(bank);
    for (size_t i = 1; i < words.size(); ++i)
        if (words[i - 1] == 32768)
            words[i] = 0;
    bank = std::bit_cast<Bank>(words);
}
struct PredictionCdfs {
    std::uint16_t index[22][17] = {
        {2048, 4096, 6144, 8192, 10240, 12288, 14336, 16384, 18432, 20480, 22528, 24576, 26624, 28672, 30720,
         32768, 0},
        {2048, 4096, 6144, 8192, 10240, 12288, 14336, 16384, 18432, 20480, 22528, 24576, 26624, 28672, 30720,
         32768, 0},
        {2048, 4096, 6144, 8192, 10240, 12288, 14336, 16384, 18432, 20480, 22528, 24576, 26624, 28672, 30720,
         32768, 0},
        {2438, 4440, 6599, 8663, 11005, 12874, 15751, 18094, 20359, 22362, 24127, 25702, 27752, 29450, 31171,
         32768, 0},
        {806, 3266, 6005, 6738, 7218, 7367, 7771, 14588, 16323, 17367, 18452, 19422, 22839, 26127, 29629, 32768,
         0},
        {2779, 3738, 4683, 7213, 7775, 8017, 8655, 14357, 17939, 21332, 24520, 27470, 29456, 30529, 31656, 32768,
         0},
        {1684, 3625, 5675, 7108, 9302, 11274, 14429, 17144, 19163, 20961, 22884, 24471, 26719, 28714, 30877, 32768,
         0},
        {1142, 3491, 6277, 7314, 8089, 8355, 9023, 13624, 15369, 16730, 18114, 19313, 22521, 26012, 29550, 32768,
         0},
        {2742, 4195, 5727, 8035, 8980, 9336, 10146, 14124, 17270, 20533, 23434, 25972, 27944, 29570, 31416, 32768,
         0},
        {1727, 3948, 6101, 7796, 9841, 12344, 15766, 18944, 20638, 22038, 23963, 25311, 26988, 28766, 31012, 32768,
         0},
        {2048, 4096, 6144, 8192, 10240, 12288, 14336, 16384, 18432, 20480, 22528, 24576, 26624, 28672, 30720,
         32768, 0},
        {2048, 4096, 6144, 8192, 10240, 12288, 14336, 16384, 18432, 20480, 22528, 24576, 26624, 28672, 30720,
         32768, 0},
        {2048, 4096, 6144, 8192, 10240, 12288, 14336, 16384, 18432, 20480, 22528, 24576, 26624, 28672, 30720,
         32768, 0},
        {2048, 4096, 6144, 8192, 10240, 12288, 14336, 16384, 18432, 20480, 22528, 24576, 26624, 28672, 30720,
         32768, 0},
        {2048, 4096, 6144, 8192, 10240, 12288, 14336, 16384, 18432, 20480, 22528, 24576, 26624, 28672, 30720,
         32768, 0},
        {2048, 4096, 6144, 8192, 10240, 12288, 14336, 16384, 18432, 20480, 22528, 24576, 26624, 28672, 30720,
         32768, 0},
        {2048, 4096, 6144, 8192, 10240, 12288, 14336, 16384, 18432, 20480, 22528, 24576, 26624, 28672, 30720,
         32768, 0},
        {2048, 4096, 6144, 8192, 10240, 12288, 14336, 16384, 18432, 20480, 22528, 24576, 26624, 28672, 30720,
         32768, 0},
        {154, 987, 1925, 2051, 2088, 2111, 2151, 23033, 23703, 24284, 24985, 25684, 27259, 28883, 30911, 32768, 0},
        {1135, 1322, 1493, 2635, 2696, 2737, 2770, 21016, 22935, 25057, 27251, 29173, 30089, 30960, 31933, 32768,
         0},
        {2048, 4096, 6144, 8192, 10240, 12288, 14336, 16384, 18432, 20480, 22528, 24576, 26624, 28672, 30720,
         32768, 0},
        {2048, 4096, 6144, 8192, 10240, 12288, 14336, 16384, 18432, 20480, 22528, 24576, 26624, 28672, 30720,
         32768, 0}};
    std::uint16_t wedge[22][3] = {{16384, 32768, 0}, {16384, 32768, 0}, {16384, 32768, 0}, {20036, 32768, 0},
                                  {24957, 32768, 0}, {26704, 32768, 0}, {27530, 32768, 0}, {29564, 32768, 0},
                                  {29444, 32768, 0}, {26872, 32768, 0}, {16384, 32768, 0}, {16384, 32768, 0},
                                  {16384, 32768, 0}, {16384, 32768, 0}, {16384, 32768, 0}, {16384, 32768, 0},
                                  {16384, 32768, 0}, {16384, 32768, 0}, {16384, 32768, 0}, {16384, 32768, 0},
                                  {16384, 32768, 0}, {16384, 32768, 0}};
    std::uint16_t imode[3][5] = {
        {1875, 11082, 27332, 32768, 0}, {2473, 9996, 26388, 32768, 0}, {4238, 11537, 25926, 32768, 0}};
    Av1IntrabcCdf mv;
    struct Fraction {
        std::uint16_t small[2][5] = {{16384, 24576, 26624, 32768, 0}, {12288, 21248, 24128, 32768, 0}};
        std::uint16_t large[5] = {8192, 17408, 21248, 32768, 0};
        std::uint16_t small_hp[3] = {20480, 32768, 0}, large_hp[3] = {16384, 32768, 0};
    } frac[2];
    std::uint16_t drl[3][3] = {{13104, 32768, 0}, {24560, 32768, 0}, {18945, 32768, 0}};
    int difference(Av1RangeDecoder &d, unsigned axis, bool integer, bool hp) {
        auto &c = mv.component[axis];
        auto &extra = frac[axis];
        bool negative = d.symbol(c.sign);
        unsigned cls = d.symbol(c.cls);
        unsigned n = 0;
        if (!cls)
            n = d.symbol(c.class0);
        else {
            n = 1u << cls;
            for (unsigned i = 0; i < cls; ++i)
                n |= d.symbol(c.bits[i]) << i;
        }
        unsigned part = integer ? 3 : cls ? d.symbol(extra.large) : d.symbol(extra.small[n]);
        unsigned last = !hp ? 1 : cls ? d.symbol(extra.large_hp) : d.symbol(extra.small_hp);
        int magnitude = int(8 * n + 2 * part + last + 1);
        return negative ? -magnitude : magnitude;
    }
    std::uint16_t interp[16][4] = {
        {31935, 32720, 32768, 0}, {5568, 32719, 32768, 0}, {422, 2938, 32768, 0}, {28244, 32608, 32768, 0},
        {31206, 31953, 32768, 0}, {4862, 32121, 32768, 0}, {770, 1152, 32768, 0}, {20889, 25637, 32768, 0},
        {31910, 32724, 32768, 0}, {4120, 32712, 32768, 0}, {305, 2247, 32768, 0}, {27403, 32636, 32768, 0},
        {31022, 32009, 32768, 0}, {2963, 32093, 32768, 0}, {601, 943, 32768, 0},  {14969, 21398, 32768, 0}};
    std::uint16_t is_inter[4][3] = {{806, 32768, 0}, {16662, 32768, 0}, {20186, 32768, 0}, {26538, 32768, 0}};
    std::uint16_t y[4][14] = {
        {22801, 23489, 24293, 24756, 25601, 26123, 26606, 27418, 27945, 29228, 29685, 30349, 32768, 0},
        {18673, 19845, 22631, 23318, 23950, 24649, 25527, 27364, 28152, 29701, 29984, 30852, 32768, 0},
        {19770, 20979, 23396, 23939, 24241, 24654, 25136, 27073, 27830, 29360, 29730, 30659, 32768, 0},
        {20155, 21301, 22838, 23178, 23261, 23533, 23703, 24804, 25352, 26575, 27016, 28049, 32768, 0}};
    std::uint16_t single[3][6][3] = {{{4897, 32768, 0},
                                      {1555, 32768, 0},
                                      {4236, 32768, 0},
                                      {8650, 32768, 0},
                                      {904, 32768, 0},
                                      {1444, 32768, 0}},
                                     {{16973, 32768, 0},
                                      {16751, 32768, 0},
                                      {19647, 32768, 0},
                                      {24773, 32768, 0},
                                      {11014, 32768, 0},
                                      {15087, 32768, 0}},
                                     {{29744, 32768, 0},
                                      {30279, 32768, 0},
                                      {31194, 32768, 0},
                                      {31895, 32768, 0},
                                      {26875, 32768, 0},
                                      {30304, 32768, 0}}};
    std::uint16_t new_mv[6][3] = {{24035, 32768, 0}, {16630, 32768, 0}, {15339, 32768, 0},
                                  {8386, 32768, 0},  {12222, 32768, 0}, {4676, 32768, 0}};
    std::uint16_t zero[2][3] = {{2175, 32768, 0}, {1054, 32768, 0}};
    std::uint16_t ref_mv[6][3] = {{23974, 32768, 0}, {24188, 32768, 0}, {17848, 32768, 0},
                                  {28622, 32768, 0}, {24312, 32768, 0}, {19923, 32768, 0}};
    std::uint16_t blend[3][3] = {{26887, 32768, 0}, {27597, 32768, 0}, {30237, 32768, 0}};
    std::uint16_t obmc[22][3] = {{16384, 32768, 0}, {16384, 32768, 0}, {16384, 32768, 0}, {10437, 32768, 0},
                                 {9371, 32768, 0},  {9301, 32768, 0},  {17432, 32768, 0}, {14423, 32768, 0},
                                 {15142, 32768, 0}, {25817, 32768, 0}, {22823, 32768, 0}, {22083, 32768, 0},
                                 {30128, 32768, 0}, {31014, 32768, 0}, {31560, 32768, 0}, {32638, 32768, 0},
                                 {16384, 32768, 0}, {16384, 32768, 0}, {23664, 32768, 0}, {20901, 32768, 0},
                                 {24008, 32768, 0}, {26879, 32768, 0}};
    std::uint16_t motion[22][4] = {
        {10923, 21845, 32768, 0}, {10923, 21845, 32768, 0}, {10923, 21845, 32768, 0}, {7651, 24760, 32768, 0},
        {4738, 24765, 32768, 0},  {5391, 25528, 32768, 0},  {19419, 26810, 32768, 0}, {5123, 23606, 32768, 0},
        {11606, 24308, 32768, 0}, {26260, 29116, 32768, 0}, {20360, 28062, 32768, 0}, {21679, 26830, 32768, 0},
        {29516, 30701, 32768, 0}, {28898, 30397, 32768, 0}, {30878, 31335, 32768, 0}, {32507, 32558, 32768, 0},
        {10923, 21845, 32768, 0}, {10923, 21845, 32768, 0}, {28799, 31390, 32768, 0}, {26431, 30774, 32768, 0},
        {28973, 31594, 32768, 0}, {29742, 31203, 32768, 0}};
};
} // namespace
struct Av1SavedCdfs {
    Av1PartitionCdfs partition;
    decltype(Av1BlockState::skip_) skip{{{31671, 32768, 0}, {16515, 32768, 0}, {4576, 32768, 0}}};
    decltype(Av1BlockState::dq_) dq{28160, 32120, 32677, 32768, 0};
    decltype(Av1BlockState::dlf_) dlf = dq;
    decltype(Av1BlockState::multi_) multi{{dq, dq, dq, dq}};
    Av1IntraModeCdfs intra;
    Av1IntraToolCdfs tools;
    Av1PaletteMapCdfs maps;
    Av1IntraTxCdfs tx;
    Av1VarTxCdf var;
    Av1ResidualCdfs residual;
    PredictionCdfs pred;
    Av1RestorationState restore;
    explicit Av1SavedCdfs(unsigned q) : residual(q) {}
    void transfer(Av1TileResidualReader &tile, bool load) {
        auto &p = tile.prefix_;
        auto copy = [load](auto &live, auto &saved) {
            if (load)
                live = saved;
            else {
                saved = live;
                reset_counts(saved);
            }
        };
        copy(p.walker_.bank_, partition);
        copy(p.blocks_.skip_, skip);
        copy(p.blocks_.dq_, dq);
        copy(p.blocks_.dlf_, dlf);
        copy(p.blocks_.multi_, multi);
        copy(p.modes_, intra);
        copy(p.tools_, tools);
        copy(p.maps_, maps);
        copy(p.tx_, tx);
        copy(p.var_tx_, var);
        copy(tile.residual_.bank_, residual);
        copy(p.restoration_.wiener_, restore.wiener_);
        copy(p.restoration_.sgr_, restore.sgr_);
        copy(p.restoration_.switchable_, restore.switchable_);
        if (!load)
            reset_counts(pred);
    }
    void attach(Av1TileResidualReader &tile, Av1VideoFrame *video) { tile.prefix_.video_ = video; }
};
void Av1VideoFrame::prepare(const Av1TileLayout &layout, const Av1Quantization &q,
                            const Av1FilterHeader &filter_header) {
    require(!layout.cols_log2 && !layout.rows_log2 && !q.segmentation, "AV1 predictive tile layout or segment");
    if (inter)
        require(!filter_header.delta_update, "AV1 predictive filter updates");
    if (primary != 7)
        entropy = std::make_shared<Av1SavedCdfs>(*refs[primary]->entropy);
    else
        entropy = std::make_shared<Av1SavedCdfs>(q.base_q);
    warped_motion = filter_header.warped_motion;
    if (inter)
        neighbors.resize(size_t(geometry.mi_rows) * geometry.mi_cols);
    motion.resize(neighbors.size());
    if (inter && filter == 4)
        filters.resize(neighbors.size());
}
void Av1VideoFrame::begin(Av1TileResidualReader &reader) {
    if (inter)
        entropy->attach(reader, this);
    if (primary != 7)
        entropy->transfer(reader, true);
}
void Av1VideoFrame::finish(Av1TileResidualReader &reader) {
    if (!geometry.disable_end_cdf)
        entropy->transfer(reader, false);
    else if (primary != 7)
        entropy = refs[primary]->entropy;
    else
        entropy->pred = PredictionCdfs{};
}
void Av1VideoFrame::modes(Av1RangeDecoder &d, Av1LeafPrefix &p, Av1IntraModeCdfs &intra, const Av1Sequence &s,
                          const Av1FramePrefix &f, int above, int left) {
    const auto &g = p.geometry;
    const auto y = g.row, x = g.col, w = g.width, h = g.height;
    auto at = [&](int r, int c) -> unsigned {
        if (r < 0 || c < 0 || unsigned(r) >= f.mi_rows || unsigned(c) >= f.mi_cols)
            return 0;
        return neighbors[size_t(r) * f.mi_cols + c];
    };
    unsigned u = at(int(y) - 1, x), v = at(y, int(x) - 1);
    unsigned ctx = y && x ? (!u && !v ? 3 : unsigned(!u || !v)) : (!x && !y ? 0 : 2 * unsigned(!u && !v));
    auto &bank = entropy->pred;
    const unsigned group = std::min(3u, unsigned(std::countr_zero(std::min(w, h))));
    const bool is_inter = d.symbol(bank.is_inter[ctx]);
    Motion cell{{}, static_cast<unsigned char>(w), static_cast<unsigned char>(h), false};
    auto save = [&]() {
        for (unsigned j = 0; j < g.visible_height; ++j)
            std::fill_n(motion.begin() + size_t(y + j) * f.mi_cols + x, g.visible_width, cell);
    };
    if (!is_inter) {
        save();
        p.modes = read_av1_intra_modes(d, intra, s, f, p.block, y, x, above, left, bank.y[group]);
        return;
    }
    auto branch = [&](unsigned i, unsigned lo, unsigned split, unsigned hi) {
        auto count = [&](unsigned ref) { return ref < lo || ref > hi ? 0 : ref < split ? 1 : -1; };
        int delta = count(u) + count(v);
        return d.symbol(bank.single[1 + (delta > 0) - (delta < 0)][i]);
    };
    unsigned ref;
    if (branch(0, 1, 5, 7))
        ref = branch(1, 5, 7, 7) ? 7 : 5 + branch(5, 5, 6, 6);
    else
        ref = branch(2, 1, 3, 4) ? 3 + branch(4, 3, 4, 4) : 1 + branch(3, 1, 2, 2);
    p.ref_id = ref;
    p.reference = &refs[ref - 1]->raster;
    p.modes.has_chroma = !s.mono && !(s.sy && h == 1 && !(y & 1)) && !(s.sx && w == 1 && !(x & 1));
    p.modes.y_mode = p.modes.uv_mode = 0;
    if (p.modes.has_chroma && (w == 1 || h == 1))
        p.overlap = this;
    Av1IntrabcStack stack;
    bool top = false, side = false, overlap = false, found_new = false;
    auto add = [&](int row, int col, unsigned weight, bool &match) {
        if (at(row, col) != ref)
            return;
        const auto &n = motion[size_t(row) * f.mi_cols + col];
        found_new |= n.explicit_mv;
        match = true;
        for (unsigned i = 0; i < stack.count; ++i) {
            auto &entry = stack.entries[i];
            if (entry.mv.row == n.mv.row && entry.mv.col == n.mv.col) {
                entry.weight += weight;
                return;
            }
        }
        if (stack.count < stack.entries.size())
            stack.entries[stack.count++] = {n.mv, weight};
    };
    auto scan = [&](bool row, int delta, bool &match) {
        int offset = 0;
        if (delta < -1) {
            delta += int((row ? y : x) & 1);
            offset = 1 - int((row ? x : y) & 1);
        }
        const unsigned length = row ? w : h;
        for (unsigned i = 0; i < std::min(16u, length);) {
            const int r = int(y) + (row ? delta : offset + int(i));
            const int c = int(x) + (row ? offset + int(i) : delta);
            if (r < 0 || c < 0 || unsigned(r) >= f.mi_rows || unsigned(c) >= f.mi_cols)
                break;
            const auto &n = motion[size_t(r) * f.mi_cols + c];
            unsigned step = std::min<unsigned>(length, row ? n.width : n.height);
            step = std::max(step, length >= 16 ? 4u : delta < -1 ? 2u : 1u);
            add(r, c, 2 * step, match);
            i += step;
        }
    };
    for (unsigned i = 1; i < g.visible_width; i += 2)
        overlap |= at(int(y) - 1, x + i) != 0;
    for (unsigned i = 1; i < g.visible_height; i += 2)
        overlap |= at(y + i, int(x) - 1) != 0;
    scan(true, -1, top);
    scan(false, -1, side);
    if (std::max(w, h) <= 16)
        add(int(y) - 1, x + w, 4, top);
    const unsigned close = top + side;
    const bool adjacent_new = found_new;
    stack.nearest = stack.count;
    for (unsigned i = 0; i < stack.nearest; ++i)
        stack.entries[i].weight += 640;
    add(int(y) - 1, int(x) - 1, 4, top);
    scan(true, -3, top);
    scan(false, -3, side);
    if (h > 1)
        scan(true, -5, top);
    if (w > 1)
        scan(false, -5, side);
    auto sort = [&](unsigned a, unsigned b) {
        std::stable_sort(stack.entries.begin() + a, stack.entries.begin() + b,
                         [](auto &left, auto &right) { return left.weight > right.weight; });
    };
    sort(0, stack.nearest);
    sort(stack.nearest, stack.count);
    unsigned total = top + side;
    unsigned nc = close == 2 ? 5 - adjacent_new : close == 1 ? 3 - adjacent_new : std::min(total, 1u);
    unsigned rc = close == 2 ? 5 : close == 1 ? 2 + total : total;
    cell.explicit_mv = !d.symbol(bank.new_mv[nc]);
    // With zero displacement a projected field stays at its source cell.
    // Invalid positions are distinguished from a valid (0,0) candidate.
    auto distance = [&](unsigned a, unsigned b) {
        const unsigned half = (1u << s.order_hint_bits) >> 1;
        return int((a - b) & (2 * half - 1)) - ((a - b) & half ? int(2 * half) : 0);
    };
    bool candidate = false;
    auto project = [&](unsigned idx) {
        auto &r = *refs[idx];
        if (r.field.empty() || r.raster.frame.mi_rows != f.mi_rows || r.raster.frame.mi_cols != f.mi_cols)
            return 0;
        const unsigned src = r.field[size_t(y | 1u) * f.mi_cols + (x | 1u)];
        if (src && std::abs(distance(r.raster.frame.order_hint, f.order_hint)) <= 31) {
            int delta = distance(r.raster.frame.order_hint, r.hints[src - 1]);
            if (delta > 0 && delta <= 31)
                candidate = true;
        }
        return 1;
    };
    if (temporal) {
        if (refs[0]->hints[6] != refs[3]->raster.frame.order_hint)
            project(0);
        int remaining = 1;
        for (unsigned i = 4; i <= 6 && remaining >= 0; ++i)
            if (distance(refs[i]->raster.frame.order_hint, f.order_hint) > 0)
                remaining -= project(i);
        if (remaining >= 0)
            project(1);
    }
    const bool global = !cell.explicit_mv && !d.symbol(bank.zero[temporal && !candidate]);
    p.global_mv = global;
    if (!global) {
        const bool near_mode = !cell.explicit_mv && d.symbol(bank.ref_mv[rc]);
        unsigned index = near_mode;
        if (cell.explicit_mv || near_mode) {
            for (unsigned end = index + 2; index < end && index + 1 < stack.count; ++index) {
                unsigned context = index >= stack.nearest ? 2 : index + 1 == stack.nearest ? 1 : 0;
                if (!d.symbol(bank.drl[context]))
                    break;
            }
        }
        auto mv = stack.entries[index].mv;
        if (cell.explicit_mv) {
            auto joint = d.symbol(bank.mv.joint);
            if (joint & 2)
                mv.row += bank.difference(d, 0, integer, high_precision);
            if (joint & 1)
                mv.col += bank.difference(d, 1, integer, high_precision);
        }
        require(std::abs(mv.row) < 16384 && std::abs(mv.col) < 16384, "AV1 vector range");
        p.displacement = cell.mv = mv;
    }
    save();
    const unsigned level = std::countr_zero(std::min(w, h));
    unsigned sz = 3 * level;
    if (std::max(w, h) == 4 * std::min(w, h))
        sz = 16 + 2 * group + (w > h);
    else if (w != h)
        sz = 3 * level + 1 + (w > h);
    else if (w > 8)
        sz = 3 * unsigned(std::countr_zero(w));
    require(sz < 22, "AV1 block size");
    if (s.interintra && sz >= 3 && sz <= 9 && d.symbol(bank.blend[group - 1])) {
        p.blend_mode = int(d.symbol(bank.imode[group - 1]));
        if (d.symbol(bank.wedge[sz]))
            p.wedge = int(d.symbol(bank.index[sz]));
        overlap = false;
    }
    if (motion_switch && group && overlap) {
        const bool warped = !integer && warped_motion && close && p.reference->frame.width == f.width;
        const auto mode = warped ? d.symbol(bank.motion[sz]) : d.symbol(bank.obmc[sz]);
        require(mode <= 1, "AV1 local warp");
        if (mode == 1)
            p.overlap = this;
    }
    if (filter == 4) {
        if (!global || !group) {
            const size_t origin = size_t(y) * f.mi_cols + x;
            for (unsigned dir = 0; dir <= s.dual_filter; ++dir) {
                unsigned a = u == ref ? filters[origin - f.mi_cols][dir] : 3;
                unsigned b = v == ref ? filters[origin - 1][dir] : 3;
                unsigned idx = dir * 8 + (a == b || b == 3 ? a : a == 3 ? b : 3);
                p.interpolation[dir] = static_cast<unsigned char>(d.symbol(bank.interp[idx]));
            }
            if (!s.dual_filter)
                p.interpolation[1] = p.interpolation[0];
        }
        for (unsigned i = 0; i < g.visible_height; ++i)
            std::fill_n(filters.begin() + size_t(y + i) * f.mi_cols + x, g.visible_width, p.interpolation);
    } else
        p.interpolation.fill(static_cast<unsigned char>(filter));
    for (unsigned i = 0; i < g.visible_height; ++i)
        std::fill_n(neighbors.begin() + size_t(y + i) * f.mi_cols + x, g.visible_width,
                    static_cast<unsigned char>(ref));
}
namespace {
// AV1 section 7.11.3.4, normative interpolation coefficients.
constexpr int subpel[6][16][8] = {{{0, 0, 0, 128, 0, 0, 0, 0},
                                   {0, 2, -6, 126, 8, -2, 0, 0},
                                   {0, 2, -10, 122, 18, -4, 0, 0},
                                   {0, 2, -12, 116, 28, -8, 2, 0},
                                   {0, 2, -14, 110, 38, -10, 2, 0},
                                   {0, 2, -14, 102, 48, -12, 2, 0},
                                   {0, 2, -16, 94, 58, -12, 2, 0},
                                   {0, 2, -14, 84, 66, -12, 2, 0},
                                   {0, 2, -14, 76, 76, -14, 2, 0},
                                   {0, 2, -12, 66, 84, -14, 2, 0},
                                   {0, 2, -12, 58, 94, -16, 2, 0},
                                   {0, 2, -12, 48, 102, -14, 2, 0},
                                   {0, 2, -10, 38, 110, -14, 2, 0},
                                   {0, 2, -8, 28, 116, -12, 2, 0},
                                   {0, 0, -4, 18, 122, -10, 2, 0},
                                   {0, 0, -2, 8, 126, -6, 2, 0}},
                                  {{0, 0, 0, 128, 0, 0, 0, 0},
                                   {0, 2, 28, 62, 34, 2, 0, 0},
                                   {0, 0, 26, 62, 36, 4, 0, 0},
                                   {0, 0, 22, 62, 40, 4, 0, 0},
                                   {0, 0, 20, 60, 42, 6, 0, 0},
                                   {0, 0, 18, 58, 44, 8, 0, 0},
                                   {0, 0, 16, 56, 46, 10, 0, 0},
                                   {0, -2, 16, 54, 48, 12, 0, 0},
                                   {0, -2, 14, 52, 52, 14, -2, 0},
                                   {0, 0, 12, 48, 54, 16, -2, 0},
                                   {0, 0, 10, 46, 56, 16, 0, 0},
                                   {0, 0, 8, 44, 58, 18, 0, 0},
                                   {0, 0, 6, 42, 60, 20, 0, 0},
                                   {0, 0, 4, 40, 62, 22, 0, 0},
                                   {0, 0, 4, 36, 62, 26, 0, 0},
                                   {0, 0, 2, 34, 62, 28, 2, 0}},
                                  {{0, 0, 0, 128, 0, 0, 0, 0},
                                   {-2, 2, -6, 126, 8, -2, 2, 0},
                                   {-2, 6, -12, 124, 16, -6, 4, -2},
                                   {-2, 8, -18, 120, 26, -10, 6, -2},
                                   {-4, 10, -22, 116, 38, -14, 6, -2},
                                   {-4, 10, -22, 108, 48, -18, 8, -2},
                                   {-4, 10, -24, 100, 60, -20, 8, -2},
                                   {-4, 10, -24, 90, 70, -22, 10, -2},
                                   {-4, 12, -24, 80, 80, -24, 12, -4},
                                   {-2, 10, -22, 70, 90, -24, 10, -4},
                                   {-2, 8, -20, 60, 100, -24, 10, -4},
                                   {-2, 8, -18, 48, 108, -22, 10, -4},
                                   {-2, 6, -14, 38, 116, -22, 10, -4},
                                   {-2, 6, -10, 26, 120, -18, 8, -2},
                                   {-2, 4, -6, 16, 124, -12, 6, -2},
                                   {0, 2, -2, 8, 126, -6, 2, -2}},
                                  {{0, 0, 0, 128, 0, 0, 0, 0},
                                   {0, 0, 0, 120, 8, 0, 0, 0},
                                   {0, 0, 0, 112, 16, 0, 0, 0},
                                   {0, 0, 0, 104, 24, 0, 0, 0},
                                   {0, 0, 0, 96, 32, 0, 0, 0},
                                   {0, 0, 0, 88, 40, 0, 0, 0},
                                   {0, 0, 0, 80, 48, 0, 0, 0},
                                   {0, 0, 0, 72, 56, 0, 0, 0},
                                   {0, 0, 0, 64, 64, 0, 0, 0},
                                   {0, 0, 0, 56, 72, 0, 0, 0},
                                   {0, 0, 0, 48, 80, 0, 0, 0},
                                   {0, 0, 0, 40, 88, 0, 0, 0},
                                   {0, 0, 0, 32, 96, 0, 0, 0},
                                   {0, 0, 0, 24, 104, 0, 0, 0},
                                   {0, 0, 0, 16, 112, 0, 0, 0},
                                   {0, 0, 0, 8, 120, 0, 0, 0}},
                                  {{0, 0, 0, 128, 0, 0, 0, 0},
                                   {0, 0, -4, 126, 8, -2, 0, 0},
                                   {0, 0, -8, 122, 18, -4, 0, 0},
                                   {0, 0, -10, 116, 28, -6, 0, 0},
                                   {0, 0, -12, 110, 38, -8, 0, 0},
                                   {0, 0, -12, 102, 48, -10, 0, 0},
                                   {0, 0, -14, 94, 58, -10, 0, 0},
                                   {0, 0, -12, 84, 66, -10, 0, 0},
                                   {0, 0, -12, 76, 76, -12, 0, 0},
                                   {0, 0, -10, 66, 84, -12, 0, 0},
                                   {0, 0, -10, 58, 94, -14, 0, 0},
                                   {0, 0, -10, 48, 102, -12, 0, 0},
                                   {0, 0, -8, 38, 110, -12, 0, 0},
                                   {0, 0, -6, 28, 116, -10, 0, 0},
                                   {0, 0, -4, 18, 122, -8, 0, 0},
                                   {0, 0, -2, 8, 126, -4, 0, 0}},
                                  {{0, 0, 0, 128, 0, 0, 0, 0},
                                   {0, 0, 30, 62, 34, 2, 0, 0},
                                   {0, 0, 26, 62, 36, 4, 0, 0},
                                   {0, 0, 22, 62, 40, 4, 0, 0},
                                   {0, 0, 20, 60, 42, 6, 0, 0},
                                   {0, 0, 18, 58, 44, 8, 0, 0},
                                   {0, 0, 16, 56, 46, 10, 0, 0},
                                   {0, 0, 14, 54, 48, 12, 0, 0},
                                   {0, 0, 12, 52, 52, 12, 0, 0},
                                   {0, 0, 12, 48, 54, 14, 0, 0},
                                   {0, 0, 10, 46, 56, 16, 0, 0},
                                   {0, 0, 8, 44, 58, 18, 0, 0},
                                   {0, 0, 6, 42, 60, 20, 0, 0},
                                   {0, 0, 4, 40, 62, 22, 0, 0},
                                   {0, 0, 4, 36, 62, 26, 0, 0},
                                   {0, 0, 2, 34, 62, 30, 0, 0}}};
unsigned kernel(unsigned filter, unsigned span) {
    return span > 4 || filter == 3 ? filter : (filter == 1 ? 5 : 4);
}
} // namespace
static void predict(const Av1Sequence &s, const Av1FramePrefix &f, const Av1LeafPrefix &p, const Av1ResidualTx &t,
                    std::span<std::uint16_t> dst, unsigned width, unsigned height) {
    auto &src = *p.reference;
    require(t.plane < src.plane_count, "AV1 invalid reference plane");
    auto &plane = src.planes[t.plane];
    auto g = av1_coeff_geometry(t.size);
    const bool scaled = src.frame.width != f.width || src.frame.height != f.height;
    if (scaled || p.displacement.row || p.displacement.col) {
        require(!scaled || (src.frame.width * 2 == f.width && src.frame.height * 2 == f.height),
                "AV1 spatial scaling ratio");
        const unsigned sx = t.plane ? s.sx : 0, sy = t.plane ? s.sy : 0;
        // Q10 source position at the first sample, including half-sample
        // offset and rounding to the nearest 1/16 filter phase.
        auto origin = [&](unsigned pos, int mv, unsigned sub) {
            return ((int(pos) * 4096 + mv * (128 >> sub) + 512) >> scaled) - 512 + 32;
        };
        const int x0 = origin(t.col, p.displacement.col, sx), y0 = origin(t.row, p.displacement.row, sy);
        const int step = 1024 >> scaled;
        auto &horiz = subpel[kernel(p.interpolation[1], width)];
        auto &vert = subpel[kernel(p.interpolation[0], height)];
        const int shift = s.depth == 12 ? 5 : 3;
        const unsigned rows = g.height + 8;
        std::vector<int> tmp(rows * g.width);
        for (unsigned y = 0; y < rows; ++y) {
            auto row = std::clamp((y0 >> 10) + int(y) - 3, 0, int(plane.height) - 1);
            for (unsigned x = 0; x < g.width; ++x) {
                const int position = x0 + int(x) * step;
                auto &weights = horiz[(position >> 6) & 15];
                int sum = 0;
                for (int k = 0; k < 8; ++k) {
                    auto col = std::clamp((position >> 10) - 3 + k, 0, int(plane.width) - 1);
                    sum += plane.samples[size_t(row) * plane.width + col] * weights[k];
                }
                tmp[y * g.width + x] = (sum + (1 << (shift - 1))) >> shift;
            }
        }
        for (unsigned y = 0; y < g.height; ++y) {
            const int position = (y0 & 1023) + int(y) * step;
            auto &weights = vert[(position >> 6) & 15];
            for (unsigned x = 0; x < g.width; ++x) {
                int sum = 0;
                for (unsigned k = 0; k < 8; ++k)
                    sum += weights[k] * tmp[((position >> 10) + k) * g.width + x];
                auto pixel = (sum + (1 << (13 - shift))) >> (14 - shift);
                dst[y * g.width + x] = std::uint16_t(std::clamp(pixel, 0, (1 << s.depth) - 1));
            }
        }
        return;
    }
    for (unsigned y = 0; y < g.height; ++y) {
        auto row = std::min(plane.height - 1, 4 * t.row + y);
        for (unsigned x = 0; x < g.width; ++x)
            dst[y * g.width + x] =
                plane.samples[size_t(row) * plane.width + std::min(plane.width - 1, 4 * t.col + x)];
    }
}
namespace {
// AV1 section 7.11.3.11. Derive only the requested mask, at the native
// block size. Chroma averages the corresponding luma mask samples.
constexpr unsigned odd[] = {0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
                            0,  0,  0,  0,  0,  0,  1,  2,  6,  18, 37, 53, 60, 63, 64, 64, 64, 64, 64, 64, 64, 64,
                            64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64};
constexpr unsigned even[] = {0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
                             0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  1,  4,  11, 27,
                             46, 58, 62, 63, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
                             64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64};
constexpr unsigned vertical[] = {0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,
                                 0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  2,  7,  21,
                                 43, 57, 62, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64,
                                 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64, 64};
constexpr unsigned weights[] = {
    60, 58, 56, 54, 52, 50, 48, 47, 45, 44, 42, 41, 39, 38, 37, 35, 34, 33, 32, 31, 30, 29, 28, 27, 26, 25,
    24, 23, 22, 22, 21, 20, 19, 19, 18, 18, 17, 16, 16, 15, 15, 14, 14, 13, 13, 12, 12, 12, 11, 11, 10, 10,
    10, 9,  9,  9,  8,  8,  8,  8,  7,  7,  7,  7,  6,  6,  6,  6,  6,  5,  5,  5,  5,  5,  4,  4,  4,  4,
    4,  4,  4,  4,  3,  3,  3,  3,  3,  3,  3,  3,  3,  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,  2,
    2,  2,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1,  1};
constexpr unsigned codebook[3][16][3] = {{
                                             {3, 4, 4},
                                             {2, 4, 4},
                                             {4, 4, 4},
                                             {5, 4, 4},
                                             {1, 4, 2},
                                             {1, 4, 4},
                                             {1, 4, 6},
                                             {0, 4, 4},
                                             {3, 4, 2},
                                             {3, 4, 6},
                                             {5, 4, 2},
                                             {5, 4, 6},
                                             {2, 2, 4},
                                             {2, 6, 4},
                                             {4, 2, 4},
                                             {4, 6, 4},
                                         },
                                         {
                                             {3, 4, 4},
                                             {2, 4, 4},
                                             {4, 4, 4},
                                             {5, 4, 4},
                                             {0, 2, 4},
                                             {0, 4, 4},
                                             {0, 6, 4},
                                             {1, 4, 4},
                                             {3, 4, 2},
                                             {3, 4, 6},
                                             {5, 4, 2},
                                             {5, 4, 6},
                                             {2, 2, 4},
                                             {2, 6, 4},
                                             {4, 2, 4},
                                             {4, 6, 4},
                                         },
                                         {
                                             {3, 4, 4},
                                             {2, 4, 4},
                                             {4, 4, 4},
                                             {5, 4, 4},
                                             {1, 4, 2},
                                             {1, 4, 6},
                                             {0, 2, 4},
                                             {0, 6, 4},
                                             {3, 4, 2},
                                             {3, 4, 6},
                                             {5, 4, 2},
                                             {5, 4, 6},
                                             {2, 2, 4},
                                             {2, 6, 4},
                                             {4, 2, 4},
                                             {4, 6, 4},
                                         }};

unsigned mask_value(unsigned direction, int x, int y) {
    if (direction & 1)
        std::swap(x, y);
    if (direction < 2)
        return vertical[x];
    if (direction >= 4)
        x = 63 - x;
    int pos = std::clamp(x - 16 + (y + 1) / 2, 0, 63);
    auto v = (y & 1 ? odd : even)[pos];
    return direction >= 4 ? 64 - v : v;
}
} // namespace
void av1_blend_reference(const Av1PredictionPlane &plane, const Av1Sequence &s, const Av1LeafPrefix &p,
                         const Av1ResidualTx &t, std::span<std::uint16_t> dst) {
    const auto &g = p.geometry;
    const unsigned sx = t.plane ? s.sx : 0, sy = t.plane ? s.sy : 0;
    unsigned bw = g.width * 4, bh = g.height * 4, w = bw >> sx, h = bh >> sy;
    auto tx = av1_coeff_geometry(t.size);
    unsigned col = g.col * 4 >> sx, row = g.row * 4 >> sy;
    unsigned x0 = t.col * 4 - col, y0 = t.row * 4 - row;
    require(bw >= 8 && bh >= 8 && bw <= 32 && bh <= 32 && x0 < w && y0 < h && tx.width <= w - x0 &&
                tx.height <= h - y0,
            "AV1 blend geometry");
    std::array<std::uint16_t, 1024> pred{};
    av1_predict_raster_intra(plane, s.depth, col, row, w, h, p.blend_mode == 3 ? 9 : p.blend_mode, 0, false, false,
                             false, false, std::span(pred).first(w * h));
    const auto &code = codebook[bh > bw ? 0 : bh < bw ? 1 : 2][std::max(0, p.wedge)];
    auto mask = [&](unsigned x, unsigned y) {
        return mask_value(code[0], 32 - (code[1] * bw >> 3) + x, 32 - (code[2] * bh >> 3) + y);
    };
    bool invert = false;
    if (p.wedge >= 0) {
        unsigned total = 0;
        for (unsigned i = 0; i < bw; ++i)
            total += mask(i, 0);
        for (unsigned j = 1; j < bh; ++j)
            total += mask(0, j);
        invert = (total + (bw + bh - 1) / 2) / (bw + bh - 1) < 32;
    }
    for (unsigned j = 0; j < tx.height; ++j)
        for (unsigned i = 0; i < tx.width; ++i) {
            unsigned x = x0 + i, y = y0 + j, m = 32;
            if (p.wedge >= 0) {
                unsigned sum = 0;
                for (unsigned r = 0; r <= sy; ++r)
                    for (unsigned c = 0; c <= sx; ++c) {
                        auto value = mask((x << sx) + c, (y << sy) + r);
                        sum += invert ? 64 - value : value;
                    }
                m = (sum + ((1u << (sx + sy)) / 2)) >> (sx + sy);
            } else if (p.blend_mode) {
                unsigned d = p.blend_mode == 1 ? y : p.blend_mode == 2 ? x : std::min(x, y);
                m = weights[d * (128 / std::max(w, h))];
            }
            auto &px = dst[j * tx.width + i];
            px = std::uint16_t((m * pred[y * w + x] + (64 - m) * px + 32) >> 6);
        }
}
void av1_predict_reference(const Av1Sequence &s, const Av1FramePrefix &f, const Av1LeafPrefix &p,
                           const Av1ResidualTx &t, std::span<std::uint16_t> dst) {
    unsigned sx = t.plane ? s.sx : 0, sy = t.plane ? s.sy : 0;
    const auto &g = p.geometry;
    unsigned width = g.width * 4 >> sx, height = g.height * 4 >> sy;
    predict(s, f, p, t, dst, width, height);
    if (!p.overlap)
        return;
    const auto &v = *p.overlap;
    // A subsampled chroma unit can cover two or four independent inter
    // blocks. If one is intra the current vector owns the entire unit.
    if (g.width == 1 || g.height == 1) {
        if (!t.plane || (width >= 4 && height >= 4))
            return;
        const unsigned r0 = (g.row >> sy) << sy, c0 = (g.col >> sx) << sx;
        for (unsigned r = 0; r < std::max(g.height, 1u << sy); ++r)
            for (unsigned c = 0; c < std::max(g.width, 1u << sx); ++c) {
                if (r0 + r >= f.mi_rows || c0 + c >= f.mi_cols ||
                    !v.neighbors[size_t(r0 + r) * f.mi_cols + c0 + c])
                    return;
            }
        auto tx = av1_coeff_geometry(t.size);
        for (unsigned r = 0; r < 1u + (height < 4); ++r)
            for (unsigned c = 0; c < 1u + (width < 4); ++c) {
                if (!r && !c && r0 == g.row && c0 == g.col)
                    continue;
                auto idx = size_t(r0 + r) * f.mi_cols + c0 + c;
                auto id = v.neighbors[idx];
                Av1LeafPrefix q;
                q.reference = &v.refs[id - 1]->raster;
                q.displacement = v.motion[idx].mv;
                q.interpolation = v.filters.empty() ? p.interpolation : v.filters[idx];
                std::array<std::uint16_t, 4096> tmp;
                predict(s, f, q, t, tmp, width, height);
                unsigned x = c * width, y = r * height;
                for (unsigned j = y; j < std::min(y + height, tx.height); ++j)
                    for (unsigned i = x; i < std::min(x + width, tx.width); ++i)
                        dst[j * tx.width + i] = tmp[j * tx.width + i];
            }
        return;
    }
    constexpr unsigned masks[] = {0,  0,  45, 64, 39, 50, 59, 64, 36, 42, 48, 53, 57, 61, 64, 64,
                                  34, 37, 40, 43, 46, 49, 52, 54, 56, 58, 60, 61, 64, 64, 64, 64,
                                  33, 35, 36, 38, 40, 41, 43, 44, 45, 47, 48, 50, 51, 52, 53, 55,
                                  56, 57, 58, 59, 60, 60, 61, 62, 64, 64, 64, 64, 64, 64, 64, 64};
    static_assert(std::size(masks) == 64);
    const auto tx = av1_coeff_geometry(t.size);
    const auto x0 = 4 * t.col, y0 = 4 * t.row;
    for (bool left : {false, true}) {
        if (left ? !g.col : (!g.row || width < 8 || height < 8))
            continue;
        unsigned len = left ? g.height : g.width;
        unsigned limit = std::min(4u, unsigned(std::countr_zero(len)));
        for (unsigned i = 0; i < len && limit;) {
            unsigned r = left ? (g.row + i) | 1u : g.row - 1, c = left ? g.col - 1 : (g.col + i) | 1u;
            if (r >= f.mi_rows || c >= f.mi_cols)
                break;
            auto index = size_t(r) * f.mi_cols + c;
            auto ref = v.neighbors[index];
            auto &cell = v.motion[index];
            unsigned step = std::clamp<unsigned>(left ? cell.height : cell.width, 2, 16);
            unsigned x = (4 * (g.col + (left ? 0 : i))) >> sx, y = (4 * (g.row + (left ? i : 0))) >> sy;
            i += step;
            if (!ref)
                continue;
            --limit;
            unsigned w = left ? std::min(width / 2, 32u >> sx) : std::min(width, 4 * step >> sx);
            unsigned h = left ? std::min(height, 4 * step >> sy) : std::min(height / 2, 32u >> sy);
            if (x >= x0 + tx.width || y >= y0 + tx.height || x + w <= x0 || y + h <= y0)
                continue;
            Av1LeafPrefix q;
            q.reference = &v.refs[ref - 1]->raster;
            q.displacement = cell.mv;
            q.interpolation = v.filters.empty() ? p.interpolation : v.filters[index];
            std::array<std::uint16_t, 4096> tmp;
            predict(s, f, q, t, tmp, w, h);
            for (unsigned j = std::max(y, y0); j < std::min(y + h, y0 + tx.height); ++j)
                for (unsigned k = std::max(x, x0); k < std::min(x + w, x0 + tx.width); ++k) {
                    unsigned pos = (j - y0) * tx.width + k - x0;
                    unsigned weight = masks[left ? w + k - x : h + j - y];
                    dst[pos] = std::uint16_t((dst[pos] * weight + tmp[pos] * (64 - weight) + 32) >> 6);
                }
        }
    }
}
std::shared_ptr<const Av1Picture> Av1Video::decode(Bytes bytes, bool layered) {
    std::shared_ptr<const Av1Picture> output;
    bool need_key = false;
    for (const auto &o : parse_av1_obus(bytes)) {
        auto payload = bytes.subspan(o.payload_offset, o.payload_size);
        require(!o.temporal_id && (!o.spatial_id || (layered && o.spatial_id == 1)), "AV1 temporal layer");
        if (o.type == 1) {
            require(payload.size() <= 65536 && !need_key, "AV1 invalid header");
            header_.assign(bytes.begin() + o.offset, bytes.begin() + o.payload_offset + o.payload_size);
            need_key = true;
            continue;
        }
        if (o.type == 2 || o.type == 15)
            continue;
        require(!header_.empty() && (o.type == 6 || o.type == 3), "AV1 missing sequence or unsupported unit");
        const auto seq = parse_av1_obus(header_).front();
        auto s = parse_av1_sequence(Bytes(header_).subspan(seq.payload_offset));
        require(!s.reduced && !s.frame_id_present && !s.film_grain, "AV1 video sequence flags");
        Bits bits{payload};
        if (bits.read()) {
            const auto slot = bits.read(3);
            require(!need_key && !output && slots_[slot] && slots_[slot]->showable && o.type == 3 &&
                        payload.size() == 1 && bits.read(4) == 8,
                    "AV1 invalid show-existing reference");
            output = slots_[slot];
            continue;
        }
        require(o.type == 6, "AV1 video frame OBU required");
        const auto type = bits.read(2);
        require(type <= 1 && (!need_key || type == 0), "AV1 predictive frame type");
        Av1VideoFrame frame;
        auto &f = frame.geometry;
        if (!type) {
            f = parse_av1_frame_prefix(payload, s);
            frame.show = true;
        } else {
            frame.inter = true;
            frame.show = bits.read();
            frame.showable = frame.show || bits.read();
            require(!bits.read(), "AV1 resilient prediction");
            f.disable_cdf = bits.read();
            f.screen_tools = s.screen_tools == 2 ? bits.read() : s.screen_tools;
            if (f.screen_tools)
                frame.integer = s.integer_mv == 2 ? bits.read() : s.integer_mv;
            require(!bits.read(), "AV1 predictive size override");
            f.order_hint = bits.read(s.order_hint_bits);
            frame.primary = bits.read(3);
            frame.refresh = bits.read(8);
            require(!s.order_hint || !bits.read(), "AV1 short references");
            for (auto &ref : frame.refs) {
                ref = slots_[bits.read(3)].get();
                require(ref, "AV1 missing reference");
            }
            f.upscaled_width = f.width = f.render_width = s.max_width;
            f.height = f.render_height = s.max_height;
            f.mi_cols = 2 * ((f.width + 7) / 8);
            f.mi_rows = 2 * ((f.height + 7) / 8);
            require((!s.superres || !bits.read()) && !bits.read(), "AV1 predictive resize");
            frame.high_precision = !frame.integer && bits.read();
            frame.filter = bits.read() ? 4 : bits.read(2);
            frame.motion_switch = bits.read();
            frame.temporal = s.ref_frame_mvs && bits.read();
            f.disable_end_cdf = f.disable_cdf || bits.read();
            f.tile_info_bit_offset = bits.offset;
        }
        need_key = false;
        const auto pixels = std::uint64_t(f.width) * f.height;
        work_ += pixels;
        require(pixels <= 4 * 1024 * 1024 && work_ <= 64 * 1024 * 1024, "AV1 video pixel budget");
        std::vector<std::uint8_t> data = header_;
        data.push_back(0x32);
        data.insert(data.end(), bytes.begin() + o.offset + 1 + o.extension,
                    bytes.begin() + o.payload_offset + o.payload_size);
        auto result = std::make_shared<Av1Picture>();
        result->raster = decode_av1_video_frame(data, frame);
        result->entropy = std::move(frame.entropy);
        result->showable = frame.showable;
        if (frame.inter) {
            result->field = std::move(frame.neighbors);
            for (unsigned i = 0; i < 7; ++i)
                result->hints[i] = frame.refs[i]->raster.frame.order_hint;
        }
        for (unsigned i = 0; i < 8; ++i)
            if (frame.refresh & (1u << i))
                slots_[i] = result;
        if (frame.show) {
            require(!output || (layered && o.spatial_id == 1), "AV1 multiple visible frames per sample");
            output = result;
        }
    }
    require(output && !need_key, "AV1 missing display frame");
    return output;
}
} // namespace cpv
