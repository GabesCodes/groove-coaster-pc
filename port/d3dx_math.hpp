/**
 * @file
 * The matrix and vector functions of Direct3D's helper library (D3DX) that the game calls, written again.
 *
 * The program does not use that library. `port/flow/screen.cpp` includes this, where `D3DXMATRIX` and `D3DXVECTOR3` of
 * `decomp/src/d3dx.h` are declared.
 */
extern "C" {
/**
 * Combines two matrices.
 * @param[out] out  Both together. May be one of the other two.
 * @param a         The one that is applied first.
 * @param b         The one that is applied second.
 * @return `out`.
 */
D3DXMATRIX* __stdcall D3DXMatrixMultiply(D3DXMATRIX* out,const D3DXMATRIX* a,const D3DXMATRIX* b){
    D3DXMATRIX r;
    for(int i=0;i<4;++i)for(int j=0;j<4;++j)
        r.m[i][j]=a->m[i][0]*b->m[0][j]+a->m[i][1]*b->m[1][j]+a->m[i][2]*b->m[2][j]+a->m[i][3]*b->m[3][j];
    *out=r;return out;
}
/**
 * Makes a matrix that moves things.
 * @param[out] out  The matrix.
 * @param x         How far along x.
 * @param y         How far along y.
 * @param z         How far along z.
 * @return `out`.
 */
D3DXMATRIX* __stdcall D3DXMatrixTranslation(D3DXMATRIX* out,float x,float y,float z){
    std::memset(static_cast<void*>(out),0,sizeof(*out));
    out->_11=out->_22=out->_33=out->_44=1;out->_41=x;out->_42=y;out->_43=z;return out;
}
/**
 * Makes a matrix that turns things around the z axis.
 * @param[out] out  The matrix.
 * @param angle     How far, in radians. Positive turns from x towards y.
 * @return `out`.
 */
D3DXMATRIX* __stdcall D3DXMatrixRotationZ(D3DXMATRIX* out,float angle){
    std::memset(static_cast<void*>(out),0,sizeof(*out));
    out->_11=out->_22=std::cos(angle);out->_12=std::sin(angle);out->_21=-out->_12;out->_33=out->_44=1;return out;
}
/**
 * Gives a vector the length 1.
 * @param[out] out  The new vector. May be the same as `v`.
 * @param v         The vector. One of length 0 stays 0.
 * @return `out`.
 */
D3DXVECTOR3* __stdcall D3DXVec3Normalize(D3DXVECTOR3* out,const D3DXVECTOR3* v){
    const float length=std::sqrt(v->x*v->x+v->y*v->y+v->z*v->z);
    const float k=length>0?1/length:0;
    out->x=v->x*k;out->y=v->y*k;out->z=v->z*k;return out;
}
}
