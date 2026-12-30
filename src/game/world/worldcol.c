/*
 * worldcol.c -- collision queries against the static world grid.
 *
 * The Xbox PDB roster has exactly 15 functions and the GCN object contains
 * the same 15 in reverse order.  With `-inline auto,deferred` the compiler
 * emits a file back to front, so the source below is in roster order.  The
 * order of the variables in .bss/.sbss confirms this independently: they are
 * defined back to front as well.
 *
 * .text       0x8000CF40..0x8000E8E8
 * extab       0x800054E0..0x80005548
 * extabindex  0x800087A0..0x8000883C
 * .rodata     0x80110720..0x80110730
 * .bss        0x8023CA40..0x8023CBA0
 * .sbss       0x80344160..0x803441A8
 * .sdata2     0x80345720..0x803457B0
 *
 * col_*, start*, end* and worldmin* are names from the Xbox PDB roster,
 * matched to these addresses by their use.  query* are descriptive names.
 */

typedef signed int s32;
typedef unsigned int u32;
typedef float f32;
typedef unsigned char u8;
typedef signed short s16;
typedef unsigned short u16;
typedef signed char s8;
typedef double f64;
#define NULL 0
#include "game/worldcol.h"

#define ABS(x) ((x) < 0.0 ? -(x) : (x))

#define VEC_COPY(out, in) \
    ((out)[0] = (in)[0], (out)[1] = (in)[1], (out)[2] = (in)[2])

/* world object record (collidable prop) */
typedef struct WObj {
    u8 _pad00[0x10];
    u32 flags;        /* 0x10 */
    u8 _pad14[4];
    struct WObj* parent; /* 0x18 */
    f32 pos[3];       /* 0x1C */
    f32* mat;         /* 0x28 */
    u8 _pad2c[4];
    f32 radius;       /* 0x30 */
    u8 _pad34;
    u8 group;         /* 0x35 collision group bits */
    u8 _pad36[2];
    s32 triBase;      /* 0x38 */
} WObj;

typedef struct Vec3 {
    f32 x;
    f32 y;
    f32 z;
} Vec3;

/* one collision triangle record (stride 0x28) */
typedef struct WorldTri {
    s16 layerLo;  /* 0x00 */
    s16 layerHi;  /* 0x02 */
    f32 scale;    /* 0x04 basis scale (inverse XZ length) */
    f32 nx;       /* 0x08 plane normal */
    f32 ny;       /* 0x0C */
    f32 nz;       /* 0x10 */
    u8  _pad14[20];
} WorldTri;

/* per-row column record of the static grid (stride 8) */
typedef struct WorldGridCol {
    u16 min;   /* 0x00 first occupied X cell   */
    u16 max;   /* 0x02 last occupied X cell    */
    u32 base;  /* 0x04 index into cell words   */
} WorldGridCol;

/* world grid description (0x8028CA8C block; only the walk fields typed) */
typedef struct WorldGridInfo {
    u8  _pad00[4];
    u8* objs;        /* 0x04 world object array, stride 0x3C */
    WorldTri* tris;  /* 0x08 triangle records          */
    WorldGridCol* cols; /* 0x0C per-Z-row column records */
    u32* cells;      /* 0x10 packed cell words (off|cnt<<22) */
    u8* lists;       /* 0x14 per-cell object/tri lists */
    f32 originX;     /* 0x18 grid origin X             */
    u8  _pad1c[4];
    f32 originZ;     /* 0x20 grid origin Z             */
    u8  _pad24[0x24];
    f32 cellW;    /* 0x48 world units per grid cell */
    f32 invCell;  /* 0x4C 1 / cellW                 */
    s32 gridW;    /* 0x50 cells across (X)          */
    s32 gridD;    /* 0x54 cells deep (Z)            */
    s32 stamp;    /* 0x58 rolling visited stamp     */
    char* marks;  /* 0x5C per-tri visited stamps    */
} WorldGridInfo;
extern WorldGridInfo gWorldInfo;
extern f32 gIdentityMatrix[];
extern u8 lbl_80127DA0[];
extern f32 lbl_8023F7E8[3];
extern f32 lbl_8023F7F8[3];             /* query start in object space */

/* Defined back to front, see the note about the order at the top. */
f32 queryStart[4];                      /* 0x8023CB90 */
f32 queryEnd[4];                        /* 0x8023CB80 */
f32 queryDir[4];                        /* 0x8023CB70 */
FloorCollisionResult lbl_8023CB28;      /* objects with flag 0x200 */
FloorCollisionResult gFloorCollisionResult;
FloorCollisionResult lbl_8023CA98;      /* walls */
FloorCollisionResult lbl_8023CA50;      /* camera */
f32 col_pos[4];                         /* 0x8023CA40 closest hit point */

f32 lbl_803441A0;                       /* length of the query */
f32 lbl_8034419C;                       /* lowest y of the query */
f32 lbl_80344198;                       /* highest y of the query */
f32 lbl_80344194;                       /* lowest accepted normal y */
f32 lbl_80344190;                       /* highest accepted normal y */
char lbl_8034418C;                      /* current visited stamp */
s32 lbl_80344188;                       /* query mode bits */
WorldTri* lbl_80344184;                 /* closest triangle */
s32 lbl_80344180;                       /* its index */
f32 worldminz;                          /* 0x8034417C */
f32 worldminx;                          /* 0x80344178 */
f32 endz;                               /* 0x80344174 */
f32 endx;                               /* 0x80344170 */
f32 startz;                             /* 0x8034416C */
f32 startx;                             /* 0x80344168 */
f32 col_dist;                           /* 0x80344164 */
WObj* col_obj;                          /* 0x80344160 */

void FatalError(const char* msg, int code);
s32 TriLineCol(WorldTri* tri, f32* hit);
f32 BTriLineCol(f32 radius, WorldTri* tri, f32* hit);
void GetWorldMat(void* node, f32* mtx, s32 mode);
void MulBodyVecMat4(f32* src, f32* dst, f32* mtx);
void CopyMat3(void* src, void* dst);
f32 NormalVector(f32* v);
f32 fqdist();
void WorldVector(f32* v, f32* out, f32* mtx);
void MulVec4Mat4(f32* v, f32* out, f32* mtx);
void WorldDynCollide(s32 flags, s32 mode, f32 minx, f32 maxx, f32 minz,
                     f32 maxz, f32 dx, f32 dz, f32 slope, f32 rad);

/* PointLineColl @0x8000E73C -- project `point` onto segment [start,end], clamp
 * to the endpoints, store the closest point in `out`, and score the distance. */
f32 PointLineColl(f32* point, f32* start, f32* end, f32* out)
{
    f32 seg[3];
    f32 delta[3];
    f32 scratch[3];
    f32 len;
    f32 t;

    seg[0] = end[0] - start[0];
    seg[1] = end[1] - start[1];
    seg[2] = end[2] - start[2];
    len = NormalVector(seg);
    delta[0] = point[0] - start[0];
    delta[1] = point[1] - start[1];
    delta[2] = point[2] - start[2];
    t = delta[0] * seg[0] + delta[1] * seg[1] + delta[2] * seg[2];
    if (t <= 0.0f) {
        len = fqdist(delta[0], delta[2]);
        len = fqdist(len, delta[1]);
        if (out != 0) {
            out[0] = start[0];
            out[1] = start[1];
            out[2] = start[2];
        }
    } else if (t >= len) {
        delta[0] = point[0] - end[0];
        delta[1] = point[1] - end[1];
        delta[2] = point[2] - end[2];
        len = fqdist(delta[0], delta[2]);
        len = fqdist(len, delta[1]);
        if (out != 0) {
            out[0] = end[0];
            out[1] = end[1];
            out[2] = end[2];
        }
    } else {
        if (out == 0) {
            out = scratch;
        }
        out[0] = seg[0] * t + start[0];
        out[1] = seg[1] * t + start[1];
        out[2] = seg[2] * t + start[2];
        delta[0] = point[0] - out[0];
        delta[1] = point[1] - out[1];
        delta[2] = point[2] - out[2];
        len = fqdist(delta[0], delta[2]);
        len = fqdist(len, delta[1]);
    }
    return len;
}

/* CreateMat3Norm @0x8000E674 -- build an orthonormal basis whose Y axis is the
 * given (scaled) surface normal; snap to the up/down identity near vertical. */
void CreateMat3Norm(f32 scale, f32* mtx, f32* normal)
{
    f32 ny = normal[1];

    if (ny > 0.999) {
        CopyMat3(gIdentityMatrix, mtx);
    } else if (ny < -0.999) {
        CopyMat3(lbl_80127DA0, mtx);
    } else {
        f32 nx;
        f32 nxs;
        f32 nz;
        f32 t;
        f32 zero;
        nz = normal[2];
        nx = normal[0];
        t = nz * scale;
        nxs = nx * scale;
        mtx[0] = -t;
        zero = 0.0f;
        mtx[1] = zero;
        mtx[2] = nxs;
        mtx[3] = zero;
        mtx[4] = nx;
        mtx[5] = ny;
        mtx[6] = nz;
        mtx[7] = zero;
        mtx[8] = -nxs * ny;
        mtx[9] = scale * (1.0f - ny * ny);
        mtx[10] = -ny * t;
        mtx[11] = zero;
    }
}

/* CTriListCollide @0x8000E3B8 -- test the query line/sweep against a list of
 * triangles, keeping the closest hit.  Returns the best (scaled) hit distance. */
f32 CTriListCollide(f32 radius, s32 base, s32 count, WorldTri** outTri,
                           s16* idxList, f32* outPt, s32 layerLo, s32 layerHi,
                           s32 noFilter)
{
    f32 best;
    f32 result;
    s32 i;
    s32 ti;
    WorldTri* tri;
    f32 d;
    f32 dd;
    f32 dot;
    f32 dx;
    f32 dy;
    f32 dz;
    f32 hit[9];

    result = -1.0f;
    best = 1.0e21f;
    for (i = 0; i < count; i++) {
        if (idxList != 0) {
            ti = base + idxList[i];
        } else {
            ti = base + i;
        }
        if (gWorldInfo.marks[ti] == lbl_8034418C) {
            continue;
        }
        gWorldInfo.marks[ti] = lbl_8034418C;
        tri = &gWorldInfo.tris[ti];
        if (noFilter == 0) {
            if (tri->ny < lbl_80344194 || tri->ny > lbl_80344190) {
                continue;
            }
            if (tri->layerHi < layerLo || tri->layerLo > layerHi) {
                continue;
            }
        }
        if (lbl_80344188 & 0x20) {
            d = TriLineCol(tri, hit) ? 0.0 : -1.0;
        } else {
            d = BTriLineCol(radius, tri, hit);
        }
        if (d >= 0.0) {
            if (lbl_80344188 & 0x20) {
                result = d;
                if (outTri != 0) {
                    *outTri = tri;
                }
                if (outPt != 0) {
                    outPt[0] = hit[0];
                    outPt[1] = hit[1];
                    outPt[2] = hit[2];
                }
                break;
            }
            if (lbl_80344188 & 0x10) {
                if (d == 0.0) {
                    dx = hit[0] - lbl_8023F7F8[0];
                    dy = hit[1] - lbl_8023F7F8[1];
                    dz = hit[2] - lbl_8023F7F8[2];
                    dd = dx * dx + dy * dy + dz * dz;
                } else {
                    dd = d * 10000.0;
                }
            } else {
                dx = hit[0] - lbl_8023F7F8[0];
                dy = hit[1] - lbl_8023F7F8[1];
                dz = hit[2] - lbl_8023F7F8[2];
                dd = dx * dx + dy * dy + dz * dz;
            }
            dot = queryDir[0] * tri->nx + queryDir[1] * tri->ny +
                  queryDir[2] * tri->nz;
            if (dot < 0.0f) {
                dot = -dot;
            }
            if (dot < 0.25) {
                dd *= 0.95;
            }
            if (dd < best) {
                best = dd;
                result = dd;
                if (outTri != 0) {
                    *outTri = tri;
                }
                if (outPt != 0) {
                    outPt[0] = hit[0];
                    outPt[1] = hit[1];
                    outPt[2] = hit[2];
                }
            }
        }
    }
    return result;
}

/* WorldObjCollide @0x8000DFEC -- sweep the query line against one world object:
 * quick sphere/line rejection, transform the query into object space, then run
 * the triangle list and record the best hit in the active result channel. */
void WorldObjCollide(f32 rad, WObj* obj, s32 count, s16* list, f32* mtx)
{
    u32 flags = obj->flags;
    f32 qx;
    f32 qy;
    f32 qz;
    f32* p;
    f32 reach;
    f32 lim;
    f32 t;
    f32 nx;
    f32 ny;
    f32 nz;
    f32 ymax;
    f32 ymin;
    f32 d;
    f32* m2;
    u8 unused[8];
    f32 v[3];
    f32 mtxBuf[16];
    WorldTri* triOut;

    if ((flags & 0x1000000) != 0) {
        if (mtx == 0) {
            GetWorldMat(obj->mat, mtxBuf, 0);
            mtx = mtxBuf;
        }
        p = mtx + 12;
    } else if ((flags & 0x1000) != 0) {
        p = obj->mat + 12;
    } else {
        p = obj->pos;
    }

    v[0] = p[0] - (qx = queryStart[0]);
    v[1] = p[1] - (qy = queryStart[1]);
    v[2] = p[2] - (qz = queryStart[2]);
    reach = obj->radius + rad;
    lim = reach + lbl_803441A0;
    t = v[0] * (nx = queryDir[0]) + v[1] * (ny = queryDir[1]) +
        v[2] * (nz = queryDir[2]);
    if (t > lim || t < -reach) {
        return;
    }
    v[0] = nx * t + qx;
    v[1] = ny * t + qy;
    v[2] = nz * t + qz;
    v[0] = p[0] - v[0];
    v[1] = p[1] - v[1];
    v[2] = p[2] - v[2];
    if (v[0] * v[0] + v[1] * v[1] + v[2] * v[2] < reach * reach) {
        goto sphere_hit;
    }
    return;

sphere_hit:
    flags = obj->flags;
    if ((flags & 0x1000000) != 0) {
        MulBodyVecMat4(queryStart, lbl_8023F7F8, mtx);
        MulBodyVecMat4(queryEnd, lbl_8023F7E8, mtx);
        ymax = mtx[5] * (lbl_8034419C - mtx[13]);
        ymin = mtx[5] * (lbl_80344198 - mtx[13]);
    } else if ((flags & 0x1000) != 0) {
        m2 = obj->mat;
        if ((flags & 1) == 0) {
            MulBodyVecMat4(queryStart, lbl_8023F7F8, m2);
            MulBodyVecMat4(queryEnd, lbl_8023F7E8, m2);
            ymax = m2[5] * (lbl_8034419C - m2[13]);
            ymin = m2[5] * (lbl_80344198 - m2[13]);
        } else {
            lbl_8023F7F8[0] = qx - m2[12];
            lbl_8023F7F8[1] = qy - m2[13];
            lbl_8023F7F8[2] = qz - m2[14];
            lbl_8023F7E8[0] = queryEnd[0] - m2[12];
            lbl_8023F7E8[1] = queryEnd[1] - m2[13];
            lbl_8023F7E8[2] = queryEnd[2] - m2[14];
            ymax = lbl_8034419C - m2[13];
            ymin = lbl_80344198 - m2[13];
        }
    } else {
        lbl_8023F7F8[0] = qx;
        lbl_8023F7F8[1] = qy;
        lbl_8023F7F8[2] = qz;
        lbl_8023F7E8[0] = queryEnd[0];
        lbl_8023F7E8[1] = queryEnd[1];
        lbl_8023F7E8[2] = queryEnd[2];
        ymax = lbl_8034419C;
        ymin = lbl_80344198;
    }

    d = CTriListCollide(rad, obj->triBase, count, &triOut, list, v,
                        (s32)(64.0 * ymax), (s32)(64.0 * ymin),
                        obj->flags & 0x40);
    if (d >= 0.0) {
        if ((obj->flags & 0x200) != 0) {
            f32* q;
            if (d < *(q = &lbl_8023CB28.hitScore)) {
                lbl_8023CB28.obj = (struct worldobj*)obj;
                *q = d;
                lbl_8023CB28.mtx[3][0] = v[0];
                lbl_8023CB28.mtx[3][1] = v[1];
                lbl_8023CB28.mtx[3][2] = v[2];
            }
        } else if (d < col_dist) {
            col_obj = obj;
            col_dist = d;
            lbl_80344184 = triOut;
            lbl_80344180 =
                (s32)((u8*)triOut - (u8*)gWorldInfo.tris) / 40;
            col_pos[0] = v[0];
            col_pos[1] = v[1];
            col_pos[2] = v[2];
        }
    }
}

/* NextGrid @0x8000DD00 -- step the grid walk to the next cell along the ray.
 * a = X-direction component (zero = walking straight along Z), b = current
 * Z-cross for the vertical case, c = dz/dx slope, d = walk radius. */
static s32 NextGrid(f32 a, f32 b, f32 c, f32 d, s32* gx, s32* gz)
{
    s32 xv = *gx;
    s32 zv = *gz;
    f32 step;
    s32 pos;
    f32 edge;
    f32 t;
    f32 minX;
    s32 idx;
    u8 _pad[8];

    if (a == 0.0) {
        if (b >= 0.0) {
            step = d;
            pos = 1;
            zv = zv + 1;
        } else {
            step = -d;
            pos = 0;
            zv = zv - 1;
        }
        edge = (f32)(xv + 1) * gWorldInfo.cellW + worldminx;
    } else {
        if (c >= 0.0) {
            step = d;
            pos = 1;
            zv = zv + 1;
        } else {
            step = -d;
            pos = 0;
            zv = zv - 1;
        }
        edge = (f32)(xv + 1) * gWorldInfo.cellW + worldminx;
        b = c * (edge - startx);
    }

    if (zv >= 0 && zv < gWorldInfo.gridD) {
        t = 2.0f * step + (startz + b);
        if (pos != 0) {
            if (t > endz) {
                t = endz;
            }
            if (zv <= (s32)(gWorldInfo.invCell * (t - worldminz))) {
                *gz = zv;
                return 1;
            }
        } else {
            if (t < endz) {
                t = endz;
            }
            if (zv >= (s32)(gWorldInfo.invCell * (t - worldminz))) {
                *gz = zv;
                return 1;
            }
        }
    }

    if (edge > endx) {
        return 0;
    }
    if (xv + 1 >= gWorldInfo.gridW) {
        return 0;
    }
    if (a == 0.0 || edge - (minX = startx) < 2.0f * d) {
        t = startz;
    } else {
        edge = edge + gWorldInfo.cellW;
        b = edge - (minX + 2.0f * d);
        if (b > 0.0) {
            t = b * c + startz;
        } else {
            t = startz;
        }
    }
    if ((pos != 0 && t > endz) || (pos == 0 && t < endz)) {
        t = endz;
    }
    idx = (s32)(gWorldInfo.invCell * (t - worldminz));
    if ((s32)(gWorldInfo.invCell * (t - worldminz)) < gWorldInfo.gridD) {
        if (idx >= 0) {
            goto commit;
        }
    }
    return 0;
commit:
    *gx = xv + 1;
    *gz = idx;
    if (xv + 1 < 0 || idx < 0) {
        FatalError("GRID ERROR", 0x800000);
    }
    return 1;
}

/* ExitCollisionEarly @0x8000DCD8 -- true when the collision mask requests the
 * fast-exit bit and a hit at distance zero was recorded. */
s32 ExitCollisionEarly(void)
{
    s32 result = 0;

    if ((lbl_80344188 & 0x20) != 0) {
        if (col_dist == 0.0) {
            result = 1;
        }
    }
    return result;
}

/* WorldCollide @0x8000D578 -- sweep a sphere/line query from `from` to `to`
 * through the static world grid (then the dynamic objects), recording the
 * closest hit in the shared collision channel and optionally writing a hit
 * basis/point back into `result`. */
u32 WorldCollide(f32 radius, void* fromv, void* tov, f32* result,
                 s32 flags, s32 mode)
{
    u8 _padTop[16];
    f32* from = (f32*)fromv;
    f32* to = (f32*)tov;
    s32 i;
    s32 offGrid = 0;
    s32 off;
    s32 cnt;
    s16 tcount;
    f32 dx;
    f32 dz;
    f32 slope;
    f32 t;
    s32 gx;
    s32 gz;
    WObj* obj;
    u32 oflags;
    u8 _pad[28];
    f32 vecBuf[3];
    f32 mtxBuf[16];

    queryStart[0] = from[0];
    queryStart[1] = from[1];
    queryStart[2] = from[2];
    queryEnd[0] = to[0];
    queryEnd[1] = to[1];
    queryEnd[2] = to[2];
    queryDir[0] = to[0] - from[0];
    queryDir[1] = to[1] - from[1];
    queryDir[2] = to[2] - from[2];
    lbl_803441A0 = NormalVector(queryDir);

    if (from[0] <= to[0]) {
        startx = from[0];
        startz = from[2];
        endx = to[0];
        endz = to[2];
    } else {
        endx = from[0];
        endz = from[2];
        startx = to[0];
        startz = to[2];
    }
    if (from[1] < to[1]) {
        lbl_8034419C = from[1] - radius;
        lbl_80344198 = to[1] + radius;
    } else {
        lbl_8034419C = to[1] - radius;
        lbl_80344198 = from[1] + radius;
    }

    dx = endx - startx;
    dz = endz - startz;
    slope = dx ? dz / dx : 0.0f;
    startx -= radius;
    endx += radius;
    if (dz >= 0.0f) {
        startz -= radius;
        endz += radius;
    } else {
        startz += radius;
        endz -= radius;
    }

    worldminx = gWorldInfo.originX;
    worldminz = gWorldInfo.originZ;
    if (endx < worldminx) {
        offGrid = 1;
    }
    if (startx < worldminx) {
        if (dx != 0.0f) {
            t = (worldminx - startx) / dx;
            t = ABS(t);
            startz += dz * t;
        }
        startx = worldminx;
    }
    if (endz < worldminz) {
        if (dz == 0.0f) {
            offGrid = 1;
        } else {
            t = (worldminz - endz) / dz;
            t = ABS(t);
            endx -= dx * t;
            endz = worldminz + 0.01;
        }
    }
    if (startz < worldminz) {
        if (dz != 0.0f) {
            t = (worldminz - startz) / dz;
            t = ABS(t);
            startx += dx * t;
        }
        startz = worldminz;
    }

    gWorldInfo.stamp = gWorldInfo.stamp + 1;
    if (gWorldInfo.stamp > 0xFF) {
        gWorldInfo.stamp = 1;
    }
    lbl_8034418C = (char)gWorldInfo.stamp;
    col_obj = 0;
    col_dist = 1.0e21f;
    lbl_8023CB28.obj = 0;
    lbl_8023CB28.hitScore = 1.0e21f;

    if (offGrid == 0) {
        gx = (s32)(gWorldInfo.invCell * (startx - worldminx));
        gz = (s32)(gWorldInfo.invCell * (startz - worldminz));
        gx = gx < 0 ? 0 :
             (gx > gWorldInfo.gridW - 1 ? gWorldInfo.gridW - 1 : gx);
        gz = gz < 0 ? 0 :
             (gz > gWorldInfo.gridD - 1 ? gWorldInfo.gridD - 1 : gz);
        do {
            WorldGridCol* col = &gWorldInfo.cols[gz];
            if (gx >= col->min && gx <= col->max) {
                u32 word = gWorldInfo.cells[col->base + (gx - col->min)];
                off = word & 0x3FFFFF;
                cnt = word >> 22;
                for (i = 0; i < cnt; i++) {
                    u8* entry = gWorldInfo.lists + off;
                    tcount = *(s16*)(entry + 2);
                    if (tcount != 0) {
                        s32 grp;
                        obj = (WObj*)(gWorldInfo.objs + *(s16*)entry * 0x3C);
                        grp = (s8)obj->group;
                        if (obj->parent != 0) {
                            grp |= (s8)obj->parent->group;
                        }
                        if ((obj->flags & flags) != 0 && (grp & mode) == 0 &&
                            obj->triBase >= 0) {
                            WorldObjCollide(radius, obj, tcount,
                                            (s16*)(entry + 4), 0);
                        }
                        if ((lbl_80344188 & 0x20) != 0 &&
                            col_dist == 0.0) {
                            break;
                        }
                        off += (tcount - 1) * 2 + 6;
                    }
                }
            }
            if ((lbl_80344188 & 0x20) != 0 &&
                col_dist == 0.0) {
                break;
            }
        } while (NextGrid(dx, dz, slope, radius, &gx, &gz) != 0);
    }

    if ((lbl_80344188 & 0x20) == 0 || col_dist != 0.0) {
        WorldDynCollide(flags, mode, startx, endx, startz,
                        endz, dx, dz, slope, radius);
    }

    if (result != 0 && col_obj != 0) {
        obj = col_obj;
        if ((obj->flags & 0x1000000) != 0 && (lbl_80344188 & 6) != 0) {
            GetWorldMat(obj->mat, mtxBuf, 0);
        }
        if ((lbl_80344188 & 4) != 0) {
            obj = col_obj;
            oflags = obj->flags;
            if ((oflags & 0x1000000) != 0) {
                WorldVector(&lbl_80344184->nx, vecBuf, mtxBuf);
                CreateMat3Norm(lbl_80344184->scale, result, vecBuf);
                NormalVector(result);
                NormalVector(result + 8);
            } else if ((oflags & 0x1000) != 0) {
                if ((oflags & 1) == 0) {
                    WorldVector(&lbl_80344184->nx, vecBuf, obj->mat);
                    CreateMat3Norm(lbl_80344184->scale, result, vecBuf);
                    NormalVector(result);
                    NormalVector(result + 8);
                } else {
                    CreateMat3Norm(lbl_80344184->scale, result,
                                   &lbl_80344184->nx);
                }
            } else {
                CreateMat3Norm(lbl_80344184->scale, result,
                               &lbl_80344184->nx);
            }
        }
        if ((lbl_80344188 & 2) != 0) {
            if ((col_obj->flags & 0x1000000) != 0) {
                MulVec4Mat4(col_pos, result + 12, mtxBuf);
            } else if ((col_obj->flags & 0x1000) != 0) {
                if ((col_obj->flags & 1) == 0) {
                    MulVec4Mat4(col_pos, result + 12, col_obj->mat);
                } else {
                    result[12] = col_pos[0] + col_obj->mat[12];
                    result[13] = col_pos[1] + col_obj->mat[13];
                    result[14] = col_pos[2] + col_obj->mat[14];
                    result[15] = 1.0f;
                }
            } else {
                result[12] = col_pos[0];
                result[13] = col_pos[1];
                result[14] = col_pos[2];
                result[15] = 1.0f;
            }
        }
        ((FloorCollisionResult*)result)->obj = (struct worldobj*)col_obj;
        ((FloorCollisionResult*)result)->hitScore = col_dist;
    }
    return (u32)col_obj;
}

/* FloorCollide @0x8000D4B8 -- vertical query through `position`. */
u32 FloorCollide(f32 radius, f32 yFrom, f32 yTo, f32* position,
                 FloorCollisionResult* result, s32 useExtra, s32 mode)
{
    f32 from[4];
    f32 to[4];

    if (result == 0) {
        result = &gFloorCollisionResult;
    }
    result->obj = NULL;
    VEC_COPY(from, position);
    VEC_COPY(to, position);
    from[1] += yFrom;
    to[1] += yTo;
    lbl_80344188 = 7;
    if (useExtra != 0) {
        lbl_80344188 |= 0x10;
    }
    lbl_80344194 = 0.5f;
    lbl_80344190 = 2.0f;
    return WorldCollide(radius, from, to, (f32*)result, 0x23C, mode);
}

/* FloorPos @0x8000D3C4 -- floor height under `position`, else `fallback`. */
f32 FloorPos(f32 fallback, f32 radius, Vec3* position, s32 mode)
{
    s32 hit = FloorCollide(radius, 4.0f, -10.0f, &position->x, NULL, 1, mode)
                  ? 1 : 0;

    if (hit != 0) {
        return gFloorCollisionResult.mtx[3][1];
    }
    return fallback;
}

u32 FastWallCollide(void* from, void* to, f32* normal, s32 mode)
{
    u32 hit;
    f32 collisionScratch[4];
    s32 queryMode = mode;

    lbl_80344188 = 0x20;
    if (normal != 0) {
        lbl_80344188 |= 2;
    }
    lbl_80344194 = -0.866f;
    lbl_80344190 = 0.866f;
    hit = WorldCollide(0.1f, from, to,
                       (f32*)&lbl_8023CA98, 0x13A, queryMode);
    if (normal != 0) {
        if (hit != 0) {
            normal[0] = lbl_8023CA98.mtx[3][0];
            normal[1] = lbl_8023CA98.mtx[3][1];
            normal[2] = lbl_8023CA98.mtx[3][2];
        } else {
            normal[2] = normal[1] = normal[0] = 0.0f;
        }
    }
    if (hit != 0) {
        return 1;
    }
    return 0;
}

u32 PlayerWallCollide(f32 radius, void* from, void* to, f32* normal)
{
    u32 hit;

    lbl_80344188 = 7;
    lbl_80344194 = -0.866f;
    lbl_80344190 = 0.866f;
    hit = WorldCollide(radius, from, to,
                       (f32*)&lbl_8023CA98, 0x13A, 1);
    if (normal != 0) {
        if (hit != 0) {
            normal[0] = lbl_8023CA98.mtx[3][0];
            normal[1] = lbl_8023CA98.mtx[3][1];
            normal[2] = lbl_8023CA98.mtx[3][2];
        } else {
            normal[2] = normal[1] = normal[0] = 0.0f;
        }
    }
    return hit;
}

u32 EnemyWallCollide(f32 radius, void* from, void* to, f32* normal)
{
    u32 hit;

    lbl_80344188 = 7;
    lbl_80344194 = -0.866f;
    lbl_80344190 = 0.866f;
    hit = WorldCollide(radius, from, to,
                       (f32*)&lbl_8023CA98, 0x13A, 2);
    if (normal != 0) {
        if (hit != 0) {
            normal[0] = lbl_8023CA98.mtx[3][0];
            normal[1] = lbl_8023CA98.mtx[3][1];
            normal[2] = lbl_8023CA98.mtx[3][2];
        } else {
            normal[2] = normal[1] = normal[0] = 0.0f;
        }
    }
    return hit;
}

/* SlideAlongWall @0x8000D034 -- push a horizontal move `vel` back out of a wall
 * plane (point `wallpt`, unit `normal`), sliding it along the surface unless the
 * remaining motion is too shallow, in which case the axis is zeroed. */
u32 SlideAlongWall(f32 radius, f32* pos, f32* vel, f32* wallpt, f32* normal)
{
    f32 pushX;
    f32 dist;
    f32 pushZ;
    s32 zdom;
    u32 result;
    f32 dx;
    f32 dz;

    dx = pos[0] + vel[0] - wallpt[0];
    dz = pos[2] + vel[2] - wallpt[2];
    dist = dx * normal[0] + dz * normal[2] - radius;
    if (ABS(vel[0]) < ABS(vel[2])) {
        zdom = 1;
    } else {
        zdom = 0;
    }
    if (dist < 0.0f) {
        result = 1;
        pushX = normal[0] * dist;
        if (zdom || (vel[0] > 0.0f && pushX > 0.0f) ||
            (vel[0] < 0.0f && pushX < 0.0f)) {
            if (ABS(pushX) < 0.5 * radius + ABS(vel[0])) {
                vel[0] -= pushX;
            } else {
                result = -1;
                vel[0] = 0.0f;
            }
        }
        pushZ = normal[2] * dist;
        if (!zdom || (vel[2] > 0.0f && pushZ > 0.0f) ||
            (vel[2] < 0.0f && pushZ < 0.0f)) {
            if (ABS(pushZ) < 0.5 * radius + ABS(vel[2])) {
                vel[2] -= pushZ;
            } else {
                result = -1;
                vel[2] = 0.0f;
            }
        }
        return result;
    }
    return 0;
}

u32 WeaponWallCollide(f32 radius, void* from, void* to, f32* normal)
{
    u32 hit;

    lbl_80344188 = 7;
    lbl_80344194 = -2.0f;
    lbl_80344190 = 2.0f;
    hit = WorldCollide(radius, from, to,
                       (f32*)&lbl_8023CA98, 0x23E, 4);
    if (normal != 0) {
        if (hit != 0) {
            normal[0] = lbl_8023CA98.mtx[3][0];
            normal[1] = lbl_8023CA98.mtx[3][1];
            normal[2] = lbl_8023CA98.mtx[3][2];
        } else {
            normal[2] = normal[1] = normal[0] = 0.0f;
        }
    }
    return hit;
}

/* Camera collision uses the common world query with the camera mask. */
s32 CameraCollide(void* from, void* to)
{
    u32 hit;

    lbl_80344188 = 3;
    lbl_80344194 = -2.0f;
    lbl_80344190 = 2.0f;
    hit = WorldCollide(0.1f, from, to, (f32*)&lbl_8023CA50, 0x3E, 0);
    if (hit != 0) {
        return 1;
    }
    return 0;
}
