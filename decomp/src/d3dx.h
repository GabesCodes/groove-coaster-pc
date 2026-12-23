/**
 * @file
 * The few pieces of the Direct3D 9 helper library (D3DX) that the game uses.
 *
 * Microsoft's names, reduced to what is needed. The small functions of the library's headers were compiled into the
 * game and are in `d3dx.cpp`. The large ones come from the library itself. Our program does not use that library:
 * `port/d3dx_math.hpp` and `port/shader_compiler.cpp` replace it.
 *
 * Vectors are rows. So `a * b` applies `a` first, then `b`.
 */
#pragma once
#include <d3d9.h>

/** A place or direction with x, y and z. 12 bytes. */
struct D3DXVECTOR3 : D3DVECTOR {
    /** Leaves the three numbers unset. */
    // EXTERN: GC471 0x0040b800 ??0D3DXVECTOR3@@QAE@XZ
    D3DXVECTOR3() {}
    /**
     * Takes the numbers from memory.
     * @param values  Three floats: x, y, z.
     */
    D3DXVECTOR3(const float* values);
    /**
     * Sets the three numbers.
     * @param newX  x.
     * @param newY  y.
     * @param newZ  z.
     */
    D3DXVECTOR3(float newX, float newY, float newZ);
    /**
     * Adds two vectors.
     * @param other  The second one.
     * @return The sum.
     */
    D3DXVECTOR3 operator+(const D3DXVECTOR3& other) const;
    /**
     * Subtracts a vector.
     * @param other  The one to take away.
     * @return The difference, which leads from `other` to this one.
     */
    D3DXVECTOR3 operator-(const D3DXVECTOR3& other) const;
    /**
     * Makes the vector longer or shorter.
     * @param by  Factor.
     * @return The new vector.
     */
    D3DXVECTOR3 operator*(float by) const;
};

/** Four numbers for a shader: a color, or whatever the shader wants. 16 bytes. */
struct D3DXVECTOR4 {
    /**
     * Sets the four numbers.
     * @param newX  x, or red.
     * @param newY  y, or green.
     * @param newZ  z, or blue.
     * @param newW  w, or alpha.
     */
    D3DXVECTOR4(float newX, float newY, float newZ, float newW);
    float x,                       ///< First number. Red in a color, 0 to 1.
        y,                         ///< Second number. Green in a color.
        z,                         ///< Third number. Blue in a color.
        w;                         ///< Fourth number. Alpha in a color.
};

/** A matrix of 4 by 4 floats. The game's own Matrix has the same layout and is often passed as this one. */
struct D3DXMATRIX : D3DMATRIX {
    /** Leaves the numbers unset. */
    // EXTERN: GC471 0x0040b800
    D3DXMATRIX() {}
    /**
     * Combines two matrices with D3DXMatrixMultiply().
     * @param other  The one that is applied second.
     * @return Both together.
     * @callers DrawNumber(), DrawGauge(), DrawPattern7()
     */
    // EXTERN: GC471 0x00425b00
    D3DXMATRIX operator*(const D3DXMATRIX& other) const;
};

/** A constant of a shader, from ID3DXConstantTable::GetConstantByName(). NULL when it has no such constant. */
typedef const char* D3DXHANDLE;

/**
 * Sets the constants of a compiled shader by their names. Made by D3DXCompileShader().
 *
 * The functions stand in the order of the library's interface. The game calls GetConstantByName(), SetFloatArray(),
 * SetVector(), SetMatrix() and `Release()`. Results are `S_OK` or an error of Direct3D, and the game ignores them.
 */
struct ID3DXConstantTable : IUnknown {
    /** The table as it is stored in the shader. Not used. */
    virtual void* __stdcall GetBufferPointer() = 0;
    /** Size of that, in bytes. Not used. */
    virtual DWORD __stdcall GetBufferSize() = 0;
    /**
     * Describes the table. Not used.
     * @param[out] desc  The description.
     * @return `S_OK` or an error.
     */
    virtual HRESULT __stdcall GetDesc(void* desc) = 0;
    /**
     * Describes a constant. Not used.
     * @param handle         The constant.
     * @param[out] desc      The descriptions.
     * @param[in,out] count  Room for how many, then how many there are.
     * @return `S_OK` or an error.
     */
    virtual HRESULT __stdcall GetConstantDesc(D3DXHANDLE handle, void* desc, UINT* count) = 0;
    /**
     * The texture stage of a sampler. Not used.
     * @param handle  The sampler.
     * @return Number of the stage.
     */
    virtual UINT __stdcall GetSamplerIndex(D3DXHANDLE handle) = 0;
    /**
     * Finds a constant by its number. Not used.
     * @param handle  The structure it belongs to, NULL for none.
     * @param index   Its number.
     * @return The constant, or NULL.
     */
    virtual D3DXHANDLE __stdcall GetConstant(D3DXHANDLE handle, UINT index) = 0;
    /**
     * Finds a constant by its name.
     * @param handle  The structure it belongs to. The game passes NULL.
     * @param name    Name of the variable in the shader, such as `s_WVS`.
     * @return The constant, or NULL.
     */
    virtual D3DXHANDLE __stdcall GetConstantByName(D3DXHANDLE handle, const char* name) = 0;
    /**
     * Finds an element of an array. Not used.
     * @param handle  The array.
     * @param index   Its number.
     * @return The element, or NULL.
     */
    virtual D3DXHANDLE __stdcall GetConstantElement(D3DXHANDLE handle, UINT index) = 0;
    /**
     * Sets all constants to the values written in the shader. Not used.
     * @param device  The device.
     * @return `S_OK` or an error.
     */
    virtual HRESULT __stdcall SetDefaults(IDirect3DDevice9* device) = 0;
    /**
     * Sets a constant from memory. Not used.
     * @param device  The device.
     * @param handle  The constant.
     * @param data    The new value.
     * @param size    Its size in bytes.
     * @return `S_OK` or an error.
     */
    virtual HRESULT __stdcall SetValue(IDirect3DDevice9* device, D3DXHANDLE handle, const void* data, UINT size) = 0;
    /**
     * Sets a truth value. Not used.
     * @param device  The device.
     * @param handle  The constant.
     * @param value   The new value.
     * @return `S_OK` or an error.
     */
    virtual HRESULT __stdcall SetBool(IDirect3DDevice9* device, D3DXHANDLE handle, BOOL value) = 0;
    /**
     * Sets an array of truth values. Not used.
     * @param device  The device.
     * @param handle  The constant.
     * @param values  The new values.
     * @param count   How many.
     * @return `S_OK` or an error.
     */
    virtual HRESULT __stdcall SetBoolArray(IDirect3DDevice9* device, D3DXHANDLE handle, const BOOL* values, UINT count) = 0;
    /**
     * Sets a whole number. Not used.
     * @param device  The device.
     * @param handle  The constant.
     * @param value   The new value.
     * @return `S_OK` or an error.
     */
    virtual HRESULT __stdcall SetInt(IDirect3DDevice9* device, D3DXHANDLE handle, int value) = 0;
    /**
     * Sets an array of whole numbers. Not used.
     * @param device  The device.
     * @param handle  The constant.
     * @param values  The new values.
     * @param count   How many.
     * @return `S_OK` or an error.
     */
    virtual HRESULT __stdcall SetIntArray(IDirect3DDevice9* device, D3DXHANDLE handle, const int* values, UINT count) = 0;
    /**
     * Sets a float. Not used.
     * @param device  The device.
     * @param handle  The constant.
     * @param value   The new value.
     * @return `S_OK` or an error.
     */
    virtual HRESULT __stdcall SetFloat(IDirect3DDevice9* device, D3DXHANDLE handle, float value) = 0;
    /**
     * Sets an array of floats. DrawNumber() and DrawWave() use it.
     * @param device  The device to draw with, GetDevice().
     * @param handle  The constant.
     * @param values  The new values.
     * @param count   How many.
     * @return `S_OK` or an error.
     */
    virtual HRESULT __stdcall SetFloatArray(IDirect3DDevice9* device, D3DXHANDLE handle, const float* values, UINT count) = 0;
    /**
     * Sets up to four floats, such as a color.
     * @param device  The device to draw with, GetDevice().
     * @param handle  The constant.
     * @param value   The new value. A shorter constant takes the first numbers.
     * @return `S_OK` or an error.
     */
    virtual HRESULT __stdcall SetVector(IDirect3DDevice9* device, D3DXHANDLE handle, const D3DXVECTOR4* value) = 0;
    /**
     * Sets an array of vectors. Not used.
     * @param device  The device.
     * @param handle  The constant.
     * @param values  The new values.
     * @param count   How many.
     * @return `S_OK` or an error.
     */
    virtual HRESULT __stdcall SetVectorArray(IDirect3DDevice9* device, D3DXHANDLE handle, const D3DXVECTOR4* values, UINT count) = 0;
    /**
     * Sets a matrix.
     * @param device  The device to draw with, GetDevice().
     * @param handle  The constant.
     * @param value   The new value.
     * @return `S_OK` or an error.
     */
    virtual HRESULT __stdcall SetMatrix(IDirect3DDevice9* device, D3DXHANDLE handle, const D3DXMATRIX* value) = 0;
};

/**
 * Makes the unit matrix, which changes nothing.
 * @param[out] out  The matrix.
 * @return `out`.
 */
D3DXMATRIX* D3DXMatrixIdentity(D3DXMATRIX* out);
/**
 * Adds two vectors.
 * @param[out] out  The sum. May be one of the other two.
 * @param a         The first.
 * @param b         The second.
 * @return `out`.
 */
D3DXVECTOR3* D3DXVec3Add(D3DXVECTOR3* out, const D3DXVECTOR3* a, const D3DXVECTOR3* b);
/**
 * Subtracts two vectors.
 * @param[out] out  `a` minus `b`. May be one of the other two.
 * @param a         The first.
 * @param b         The one to take away.
 * @return `out`.
 */
D3DXVECTOR3* D3DXVec3Subtract(D3DXVECTOR3* out, const D3DXVECTOR3* a, const D3DXVECTOR3* b);
/**
 * Makes a vector longer or shorter.
 * @param[out] out  The new vector. May be `v`.
 * @param v         The vector.
 * @param by        Factor.
 * @return `out`.
 */
D3DXVECTOR3* D3DXVec3Scale(D3DXVECTOR3* out, const D3DXVECTOR3* v, float by);
/**
 * The cross product: a vector at right angles to both.
 * @param[out] out  The product. May be one of the other two.
 * @param a         The first.
 * @param b         The second.
 * @return `out`.
 */
D3DXVECTOR3* D3DXVec3Cross(D3DXVECTOR3* out, const D3DXVECTOR3* a, const D3DXVECTOR3* b);
/**
 * A place on the straight line between two others.
 * @param[out] out  The place. May be one of the other two.
 * @param a         The place for 0.
 * @param b         The place for 1.
 * @param part      How far, 0 to 1.
 * @return `out`.
 */
D3DXVECTOR3* D3DXVec3Lerp(D3DXVECTOR3* out, const D3DXVECTOR3* a, const D3DXVECTOR3* b, float part);

extern "C" {
/**
 * Combines two matrices. From the library.
 * @param[out] out  Both together. May be one of the other two.
 * @param a         The one that is applied first.
 * @param b         The one that is applied second.
 * @return `out`.
 */
// EXTERN: GC471 0x00504bb8
D3DXMATRIX* __stdcall D3DXMatrixMultiply(D3DXMATRIX* out, const D3DXMATRIX* a, const D3DXMATRIX* b);
/**
 * Makes a matrix that moves. From the library.
 * @param[out] out  The matrix. Its old content is lost.
 * @param x         How far in x.
 * @param y         How far in y.
 * @param z         How far in z.
 * @return `out`.
 */
// EXTERN: GC471 0x00504bac
D3DXMATRIX* __stdcall D3DXMatrixTranslation(D3DXMATRIX* out, float x, float y, float z);
/**
 * Makes a matrix that turns around the z axis. From the library.
 * @param[out] out  The matrix. Its old content is lost.
 * @param angle     Radians, from the x axis toward the y axis.
 * @return `out`.
 */
// EXTERN: GC471 0x00504bb2
D3DXMATRIX* __stdcall D3DXMatrixRotationZ(D3DXMATRIX* out, float angle);
/**
 * Gives a vector the length 1. From the library.
 * @param[out] out  The new vector. May be `v`.
 * @param v         The vector.
 * @return `out`. Our program gives 0 0 0 for a vector without length.
 */
// EXTERN: GC471 0x00504bbe
D3DXVECTOR3* __stdcall D3DXVec3Normalize(D3DXVECTOR3* out, const D3DXVECTOR3* v);
}

/** The Direct3D device that everything is drawn with. From the engine. Our program answers with its own window's. */
// EXTERN: GC471 0x00453120
IDirect3DDevice9* GetDevice();
