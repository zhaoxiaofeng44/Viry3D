"""Minimal 4x4 matrix / quaternion helpers, Unity conventions.

Row-major storage, column-vector convention (M * v), TRS = T * R * S.
Quaternions are (x, y, z, w), same component order as Unity.
Pure python (math only); used by solve_axis.py and export_hs_model.py.
"""

import math


def quat_to_mat(q):
    x, y, z, w = q
    n = math.sqrt(x * x + y * y + z * z + w * w)
    if n == 0:
        return identity()
    x, y, z, w = x / n, y / n, z / n, w / n
    return [
        [1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w), 0],
        [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w), 0],
        [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y), 0],
        [0, 0, 0, 1],
    ]


def identity():
    return [[1, 0, 0, 0], [0, 1, 0, 0], [0, 0, 1, 0], [0, 0, 0, 1]]


def mat_mul(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(4)) for j in range(4)] for i in range(4)]


def trs(pos, rot, scale):
    r = quat_to_mat(rot)
    out = [row[:] for row in r]
    for i in range(3):
        out[i][0] *= scale[0]
        out[i][1] *= scale[1]
        out[i][2] *= scale[2]
        out[i][3] = pos[i]
    return out


def mat_vec_mul(m, v):
    return [sum(m[i][k] * v[k] for k in range(4)) for i in range(4)]


def transform_point(m, p):
    r = mat_vec_mul(m, [p[0], p[1], p[2], 1.0])
    return r[:3]


def transform_dir(m, p):
    r = mat_vec_mul(m, [p[0], p[1], p[2], 0.0])
    return r[:3]


def mat_inverse(m):
    """General 4x4 inverse (Gauss-Jordan), fine for one-off tooling."""
    n = 4
    aug = [[m[i][j] for j in range(n)] + [1.0 if i == j else 0.0 for j in range(n)]
           for i in range(n)]
    for col in range(n):
        piv = max(range(col, n), key=lambda r: abs(aug[r][col]))
        if abs(aug[piv][col]) < 1e-12:
            raise ValueError("singular matrix")
        aug[col], aug[piv] = aug[piv], aug[col]
        inv = 1.0 / aug[col][col]
        aug[col] = [c * inv for c in aug[col]]
        for r in range(n):
            if r != col and aug[r][col] != 0.0:
                f = aug[r][col]
                aug[r] = [a - f * b for a, b in zip(aug[r], aug[col])]
    return [row[n:] for row in aug]


def node_world_matrices(root):
    """Walk a reference JSON node tree; return name -> (world matrix, path)."""
    out = {}

    def walk(node, parent_m, parent_path):
        m = mat_mul(parent_m, trs(node["pos"], node["rot"], node["scale"]))
        path = parent_path + "/" + node["name"] if parent_path else node["name"]
        out.setdefault(node["name"], (m, path))
        for c in node["children"]:
            walk(c, m, path)

    walk(root, identity(), "")
    return out


# --- axis solver ---------------------------------------------------------

def signed_permutation_matrices():
    """All 48 3x3 signed permutation matrices as (matrix, det)."""
    import itertools
    out = []
    for perm in itertools.permutations(range(3)):
        for signs in itertools.product([1.0, -1.0], repeat=3):
            m = [[0.0] * 3 for _ in range(3)]
            for i in range(3):
                m[i][perm[i]] = signs[i]
            # determinant
            det = (m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1])
                   - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0])
                   + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]))
            out.append((m, int(round(det))))
    return out


def solve_axis(blender_points, unity_points, scales=(1.0, 0.01, 100.0, 0.1, 10.0)):
    """Find (C, s) minimizing sum |s * (C + t) * p_b - p_u|^2 over paired points.

    C is a signed permutation matrix; translation t is solved by centroid
    alignment (should be ~0 for matched rigs, but absorbing a constant offset
    makes the fit robust). Returns (best, report_lines).
    """
    n = len(blender_points)
    cb = [sum(p[i] for p in blender_points) / n for i in range(3)]
    cu = [sum(p[i] for p in unity_points) / n for i in range(3)]

    best = None
    for C, det in signed_permutation_matrices():
        for s in scales:
            # translation from centroids
            cc = [sum(C[i][k] * cb[k] for k in range(3)) for i in range(3)]
            t = [cu[i] - s * cc[i] for i in range(3)]
            err = 0.0
            worst = 0.0
            for pb, pu in zip(blender_points, unity_points):
                for i in range(3):
                    v = s * sum(C[i][k] * pb[k] for k in range(3)) + t[i]
                    d = v - pu[i]
                    err += d * d
                    worst = max(worst, abs(d))
            if best is None or err < best[0]:
                best = (err, C, s, t, det, worst)

    err, C, s, t, det, worst = best
    rms = math.sqrt(err / max(1, len(blender_points) * 3))
    return {
        "C": C, "scale": s, "translate": t, "det": det,
        "rms": rms, "worst": worst, "pairs": len(blender_points),
    }


def axis_matrix4(C, s, t):
    """Promote solved 3x3 C, uniform scale s, translation t to a 4x4."""
    m = identity()
    for i in range(3):
        for j in range(3):
            m[i][j] = s * C[i][j]
        m[i][3] = t[i]
    return m
