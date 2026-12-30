#pragma once
#include "Icosphere.h"
// p 為變形後位置，u 為原始徑向方向，n 僅供光照。
void calculateNormals(const vector<V> &p, const vector<V> &u, const Triangles &f, vector<V> &n);
