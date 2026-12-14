# Culling, LOD & Triangle-Savings Mathematics

## 1. Gribb-Hartmann 6-Plane Frustum Extraction

Given a column-major OpenGL clip-space View-Projection matrix $M = P \cdot V$ with rows $r_0, r_1, r_2, r_3 \in \mathbb{R}^4$ (where $r_k = (M_{0,k}, M_{1,k}, M_{2,k}, M_{3,k})$), any world-space point $\mathbf{x} = (x, y, z, 1)^T$ transforms to clip space $\mathbf{c} = (c_x, c_y, c_z, c_w)^T$ with $c_k = r_k \cdot \mathbf{x}$.

For OpenGL normalized device coordinates $[-1, 1]^3$, points inside the viewing volume satisfy $-c_w \le c_x, c_y, c_z \le c_w$, yielding six half-space planes $\mathbf{n} \cdot \mathbf{p} + d \ge 0$:

$$
\begin{aligned}
\text{Left:}   \quad & r_3 + r_0 \\
\text{Right:}  \quad & r_3 - r_0 \\
\text{Bottom:} \quad & r_3 + r_1 \\
\text{Top:}    \quad & r_3 - r_1 \\
\text{Near:}   \quad & r_3 + r_2 \\
\text{Far:}    \quad & r_3 - r_2
\end{aligned}
$$

Each plane $(a, b, c, d)$ is normalized by $\|\mathbf{n}\| = \sqrt{a^2 + b^2 + c^2}$ in `Frustum::fromViewProjection`.

---

## 2. AABB vs. Frustum Intersection (Positive-Vertex Test)

For an axis-aligned bounding box $[\mathbf{b}_{\min}, \mathbf{b}_{\max}]$ and plane $(\mathbf{n}, d)$, the corner maximizing $\mathbf{n} \cdot \mathbf{p} + d$ is the **positive vertex (p-vertex)**:

$$
p_i =
\begin{cases}
b_{\max, i}, & n_i \ge 0 \\
b_{\min, i}, & n_i < 0
\end{cases}
\qquad i \in \{x, y, z\}
$$

If $\mathbf{n} \cdot \mathbf{p} + d < 0$ for any of the 6 planes, the entire AABB lies strictly outside that half-space and is culled (`Frustum::intersects` returns `false`).

---

## 3. Dynamic LOD Selection, Hysteresis & Popping Delay

Default distance thresholds ($s$ = HUD `lodDistanceScale`):
- $\text{LOD0}$: $d \le 90s\text{ m}$ (Terrain `16×16` quads = `512` tris; Props 100%)
- $\text{LOD1}$: $d \le 190s\text{ m}$ (Terrain `8×8` quads = `128` tris; Props ~35%)
- $\text{LOD2}$: $d \le 340s\text{ m}$ (Terrain `4×4` quads = `32` tris; Props ~10%)
- $\text{Billboard}$: $d > 340s\text{ m}$ (Terrain `2×2` quads = `8` tris; Props `2` tris FBO billboard)

A hysteresis band $h = 8s\text{ m}$ prevents rapid oscillation at boundary distances. Additionally, `DelayedLodState` holds the active LOD until a desired transition persists for `poppingDelaySeconds`, allowing visual inspection of LOD popping in real time.

---

## 4. Exact Telescoping Triangle-Savings Math

Let the pipeline track monotonic triangle counts at every stage of frame $f$:

$$
T_{\text{world}} \ge T_{\text{grid}} \ge T_{\text{frustum}} \ge T_{\text{occlusion}} \ge T_{\text{rendered}} \ge 0
$$

- $T_{\text{world}}$: Baseline LOD0 triangles across all $157 \times 157 = 24{,}649$ chunks in the $10 \times 10\text{ km}$ world.
- $T_{\text{grid}}$: LOD0 triangles inside the active streaming bubble.
- $T_{\text{frustum}}$: LOD0 triangles surviving 6-plane frustum culling.
- $T_{\text{occlusion}}$: LOD0 triangles surviving hardware occlusion queries (`GL_ANY_SAMPLES_PASSED`).
- $T_{\text{rendered}}$: Actual triangles submitted to the GPU after LOD simplification and billboards.

### World-Relative Telescoping Percentages

Each stage's contribution relative to the total unoptimized world satisfies an exact telescoping sum (`core/src/Metrics.cpp`):

$$
\begin{aligned}
\text{Grid\%}      &= \frac{T_{\text{world}} - T_{\text{grid}}}{T_{\text{world}}} \times 100 \\
\text{Frustum\%}   &= \frac{T_{\text{grid}} - T_{\text{frustum}}}{T_{\text{world}}} \times 100 \\
\text{Occlusion\%} &= \frac{T_{\text{frustum}} - T_{\text{occlusion}}}{T_{\text{world}}} \times 100 \\
\text{LOD\%}       &= \frac{T_{\text{occlusion}} - T_{\text{rendered}}}{T_{\text{world}}} \times 100
\end{aligned}
$$

$$
\text{Grid\%} + \text{Frustum\%} + \text{Occlusion\%} + \text{LOD\%} = \frac{T_{\text{world}} - T_{\text{rendered}}}{T_{\text{world}}} \times 100 = \text{Total\%}
$$

### Stage-Local Reduction Percentages

To measure how effective each local pass is on its own input set:

$$
\text{Frustum}_{\text{local}}\% = \frac{T_{\text{grid}} - T_{\text{frustum}}}{T_{\text{grid}}} \times 100, \quad
\text{Occlusion}_{\text{local}}\% = \frac{T_{\text{frustum}} - T_{\text{occlusion}}}{T_{\text{frustum}}} \times 100, \quad
\text{LOD}_{\text{local}}\% = \frac{T_{\text{occlusion}} - T_{\text{rendered}}}{T_{\text{occlusion}}} \times 100
$$
