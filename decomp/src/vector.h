/**
 * @file
 * Vectors, colors, rotations and matrices as the game code uses them.
 *
 * Working names. The conventions, which hold in every file:
 * - **Axes**: y is up. A Rotation of 0 looks along +z, a yaw of 90 degrees along +x, a pitch of 90 degrees along +y.
 *   Cameras look along the -z axis of their own space, x to the right.
 * - **Points are rows.** A point is multiplied from the left: `point * matrix`. So Matrix::m is `m[row][column]`, and
 *   the last row, `m[3]`, holds the shift. Direct3D 9 has the same layout.
 * - **Order**: Matrix::Multiply() puts the new matrix in front. It acts on a point first, the old one after it. To go
 *   from a model to the screen, begin with the projection, then multiply by the camera, then by the place.
 * - **Angles** are in degrees unless a name or a text says radians.
 */
#pragma once
#include <math.h>

struct Matrix;

/** A point or direction in space. 12 bytes. Not set when made. */
struct Vec3 {
    float x,                       ///< First number.
          y,                       ///< Second number. Up, in the stage.
          z;                       ///< Third number.

    /**
     * Copies another vector.
     * @param other  The vector to copy.
     */
    // EXTERN: GC471 0x00424840
    void Set(const Vec3& other);
    /**
     * Sets the three numbers.
     * @param newX  Value for #x.
     * @param newY  Value for #y.
     * @param newZ  Value for #z.
     */
    // EXTERN: GC471 0x00435f90
    void Place(float newX, float newY, float newZ);
    /**
     * The same as Set().
     * @param other  The vector to copy.
     * @return This vector.
     */
    Vec3& operator=(const Vec3& other);
    /**
     * Multiplies all three numbers.
     * @param by  Factor.
     */
    void Scale(float by);
    /**
     * Divides all three numbers. 0 is not caught.
     * @param by  Divisor.
     * @callers CTuneGameManager::UpdateFeedback()
     */
    void Divide(float by);
    /**
     * Subtracts another vector.
     * @param other  What to take off.
     */
    void Subtract(const Vec3& other);
    /**
     * Adds another vector.
     * @param other  What to add.
     */
    void Add(const Vec3& other);
    /**
     * The same as Scale().
     * @param by  Factor.
     * @return This vector.
     */
    Vec3& operator*=(float by);
    /**
     * The same as Subtract().
     * @param other  What to take off.
     * @return This vector.
     */
    Vec3& operator-=(const Vec3& other);
    /**
     * The same as Add().
     * @param other  What to add.
     * @return This vector.
     */
    Vec3& operator+=(const Vec3& other);
    /**
     * Becomes the cross product `this x other`: at right angles to both. x cross y is z.
     * @param other  Second factor.
     * @callers Matrix::LookAt(), ViewPoint::SetUp(), Judge::PlaceEffect()
     */
    void Cross(const Vec3& other);
    /** The length. */
    float Length();
    /** Brings the length to 1. A vector of length 0 stays 0. */
    void Normalize();
    /**
     * Moves this point through a matrix, with its shift.
     *
     * Ignores the fourth column. So a projection does not divide by the depth here, see Vec4::Transform().
     * @param matrix  The matrix.
     * @return The new point. This vector is changed to the same.
     */
    Vec3 Transform(const Matrix& matrix);
    /**
     * Copies x, y and z of a Vec4 and drops w.
     * @param other  Where to take them from.
     * @callers SparkSet::Start(), CTuneGameManager::OnScreen()
     */
    void Take(const struct Vec4& other);
};

/** A point with a fourth number, for projections. 16 bytes. Not set when made. */
struct Vec4 {
    float x,                       ///< First number.
          y,                       ///< Second number.
          z,                       ///< Third number.
          w;                       ///< 1 for a point. After a projection the depth in front of the camera, by which the
                                   ///< others must be divided.

    /**
     * Copies another vector.
     * @param other  The vector to copy.
     */
    // EXTERN: GC471 0x00435fc0
    void Set(const Vec4& other);
    /**
     * Sets the four numbers.
     * @param newX  Value for #x.
     * @param newY  Value for #y.
     * @param newZ  Value for #z.
     * @param newW  Value for #w.
     */
    // EXTERN: GC471 0x00436000
    void Place(float newX, float newY, float newZ, float newW);
    /**
     * Moves this point through a matrix. Does not divide by #w.
     * @param matrix  The matrix.
     * @return The new point. This vector is changed to the same.
     * @callers SparkSet::Start(), SparkSet::Update(), CTuneGameManager::OnScreen(), ToScreen()
     */
    Vec4 Transform(const Matrix& matrix);
};

/** A color with 0 to 1 for each part. 16 bytes. Nothing keeps the parts inside that range. */
struct Color {
    float r,                       ///< Red.
          g,                       ///< Green.
          b,                       ///< Blue.
          a;                       ///< Alpha, 0 is invisible.

    /** Makes an opaque white. */
    // EXTERN: GC471 0x00412190 ??0Color@@QAE@XZ
    Color();
    /**
     * Makes a copy.
     * @param other  The color to copy.
     */
    // EXTERN: GC471 0x00437d80 ??0Color@@QAE@ABU0@@Z
    Color(const Color& other);
    /**
     * Sets the color from a number as the chart files have it.
     * @param rgba  Red in the highest byte, then green, blue and alpha, 0 to 255 each.
     */
    void Unpack(int rgba);
    /**
     * Copies another color.
     * @param other  The color to copy.
     */
    // EXTERN: GC471 0x00435fc0
    void Set(const Color& other);
    /**
     * The same as Set().
     * @param other  The color to copy.
     * @return This color.
     */
    // EXTERN: GC471 0x00437dc0
    Color& operator=(const Color& other);
    /**
     * Sets the four parts, 0 to 1.
     * @param newR  Red.
     * @param newG  Green.
     * @param newB  Blue.
     * @param newA  Alpha.
     */
    // EXTERN: GC471 0x00436000
    void Place(float newR, float newG, float newB, float newA);
    /**
     * The opposite of Unpack(). Rounds down.
     * @return RGBA with red in the highest byte. A part above 1 spoils the parts before it.
     * @callers CTuneGameManager::DrawScenery(), CTuneGameManager::DrawStage()
     */
    int Pack();
    /**
     * Multiplies part by part, alpha too.
     * @param other  The other color. White changes nothing.
     * @callers CTuneGameManager::DrawProps(), for a prop with a parent
     */
    void Tint(const Color& other);
    /**
     * Subtracts part by part. Used to run from one color into another.
     * @param other  What to take off.
     * @return This color.
     * @callers CTuneGameManager::PropColor()
     */
    // EXTERN: GC471 0x0043b640
    Color& operator-=(const Color& other);
    /**
     * Multiplies all four parts.
     * @param by  Factor.
     * @return This color.
     * @callers CTuneGameManager::PropColor()
     */
    // EXTERN: GC471 0x0043b6a0
    Color& operator*=(float by);
    /**
     * Adds part by part.
     * @param other  What to add.
     * @return This color.
     * @callers CTuneGameManager::PropColor()
     */
    // EXTERN: GC471 0x0043b5e0
    Color& operator+=(const Color& other);
};

/**
 * A rotation as three angles, in degrees. 12 bytes. Only Placement::turn holds radians.
 *
 * As a matrix it turns a point by the roll first, then by the pitch, then by the yaw.
 */
struct Rotation {
    float yaw,                     ///< Around y. 0 looks along +z, 90 along +x.
          pitch,                   ///< Up and down. 90 looks along +y.
          roll;                    ///< Around z, from x towards y.

    /** Makes a rotation of 0. */
    // EXTERN: GC471 0x00436b70 ??0Rotation@@QAE@XZ
    Rotation();
    /**
     * Makes a copy.
     * @param other  The rotation to copy.
     */
    // EXTERN: GC471 0x00424820 ??0Rotation@@QAE@ABU0@@Z
    Rotation(const Rotation& other);
    /**
     * Copies another rotation.
     * @param other  The rotation to copy.
     * @return This rotation.
     */
    Rotation& operator=(const Rotation& other);
    /**
     * Copies another rotation.
     * @param other  The rotation to copy.
     */
    // EXTERN: GC471 0x00424840
    void Set(const Rotation& other);
    /**
     * Sets the three angles.
     * @param newYaw    Value for #yaw.
     * @param newPitch  Value for #pitch.
     * @param newRoll   Value for #roll.
     */
    // EXTERN: GC471 0x00435f90
    void Place(float newYaw, float newPitch, float newRoll);
    /** Sets all angles to 0. Called by ModelPose::SetModel(). */
    void Clear();
    /** Whether any angle is not 0. */
    // EXTERN: GC471 0x00436ba0
    bool IsSet() const;
    /** The rotation as a matrix, from angles in degrees. */
    Matrix ToMatrix() const;
    /** The same, but takes the angles as radians. Called by Placement::ToMatrix(). */
    Matrix ToMatrixRadians() const;
    /**
     * The step that this rotation looks along.
     *
     * The roll does not matter.
     * @param distance  Length of the step. Negative goes backwards.
     * @return For a distance of 1: x is sin(yaw) cos(pitch), y is sin(pitch), z is cos(yaw) cos(pitch).
     * @callers StageData::ViewAt(), StageData::Prepare()
     */
    Vec3 Forward(float distance) const;
    /**
     * Looks along a direction. The opposite of Forward().
     *
     * The yaw lies between -180 and 180, the pitch between -90 and 90, the roll is 0. All 0 for a direction without
     * length.
     * @param direction  Any length.
     * @callers StageData::Prepare(), CTuneGameManager::UpdateFeedback(), Avatar::Draw()
     */
    void FromDirection(const Vec3& direction);
    /**
     * Subtracts angle by angle.
     * @param other  What to take off.
     * @return This rotation.
     * @callers CTuneGameManager::PropMatrix()
     */
    Rotation& operator-=(const Rotation& other);
    /**
     * Multiplies all angles.
     * @param by  Factor.
     * @return This rotation.
     * @callers CTuneGameManager::PropMatrix()
     */
    Rotation& operator*=(float by);
    /**
     * Adds angle by angle. No angle is brought back below 360.
     * @param other  What to add.
     * @return This rotation.
     * @callers CTuneGameManager::PropMatrix()
     */
    Rotation& operator+=(const Rotation& other);
};

/** A rotation as a quaternion. 16 bytes. Only a step on the way from angles to a matrix. */
struct Quaternion {
    float w,                       ///< Cosine of half the angle.
          x,                       ///< Axis, times the sine of half the angle.
          y,                       ///< The same for y.
          z;                       ///< The same for z.

    /** Makes the quaternion that does not turn. */
    // EXTERN: GC471 0x0043bff0
    Quaternion();
    /**
     * Sets it from three angles in radians: turn by the roll first, then by the pitch, then by the yaw.
     *
     * All turn from one axis towards the next one, so a positive pitch looks down. Rotation::ToMatrix() passes its
     * pitch with the opposite sign.
     * @param pitch  Around x, from y towards z.
     * @param yaw    Around y, from z towards x.
     * @param roll   Around z, from x towards y.
     * @callers Rotation::ToMatrix(), Rotation::ToMatrixRadians(), Avatar::Draw()
     */
    void SetEuler(float pitch, float yaw, float roll);
    /** The rotation as a matrix. The length of the quaternion must be 1. */
    Matrix ToMatrix() const;
};

/** Where a camera is and what it looks at. 44 bytes. StageData::ViewAt() makes one for each frame. */
struct ViewPoint {
    Vec3 eye;                      ///< +00 Place of the camera.
    Vec3 target;                   ///< +0C Point it looks at.
    Vec3 up;                       ///< +18 Direction that is up in the picture, length 1.
    unsigned char tilted;                   ///< +24 A copy of CameraKey::parallel. Has nothing to do with tilt, and
                                            ///< nothing reads it.
    float parallel;                ///< +28 Named the wrong way round: 1 is perspective, 0 a parallel projection.
                                   ///< Between them a mix, see Projection().

    /** Sets nothing. */
    // EXTERN: GC471 0x0040b800
    ViewPoint();
    /**
     * Copies another view.
     * @param other  The view to copy.
     * @callers StageData::ViewAt()
     */
    void Assign(const ViewPoint& other);
    /**
     * The same as Assign().
     * @param other  The view to copy.
     * @return This view.
     */
    ViewPoint& operator=(const ViewPoint& other);
    /**
     * Works out #up from eye and target.
     *
     * Without a tilt +y is up. If the camera looks straight up or down, +z is.
     * @param degrees  Tilt of the camera around its line of sight, clockwise as the camera sees it. So the picture
     *                 leans to the left.
     * @callers StageData::ViewAt()
     */
    void SetUp(float degrees);
};

/**
 * A matrix of 4 x 4 numbers. 64 bytes. Not set when made. See the conventions at the top of this file.
 *
 * Functions with a noun set the whole matrix. Stretch(), Move(), Turn(), TurnRadians() and Multiply() go on from what
 * is there.
 */
struct Matrix {
    float m[4][4];                 ///< `m[row][column]`. Row 3 is the shift.

    /**
     * Becomes a rotation around an axis. See RotateAbout().
     * @param axis     Axis through the origin. Any length but 0.
     * @param degrees  Angle in degrees.
     */
    // EXTERN: GC471 0x00436b40
    void Rotate(const Vec3& axis, float degrees);
    /**
     * Copies another matrix.
     * @param other  The matrix to copy.
     */
    void Copy(const Matrix& other);
    /**
     * Subtracts number by number.
     * @param other  What to take off.
     * @callers Projection()
     */
    void Subtract(const Matrix& other);
    /**
     * Adds number by number.
     * @param other  What to add.
     * @callers Projection()
     */
    void Add(const Matrix& other);
    /**
     * Multiplies all 16 numbers. For a matrix that sizes a point see Scaling().
     * @param by  Factor.
     * @callers Projection()
     */
    void Scale(float by);
    /** Swaps rows and columns. For a pure rotation this is the opposite rotation. */
    void Transpose();
    /** Becomes the matrix that changes nothing. */
    void Identity();
    /**
     * Becomes a parallel projection. The camera looks along -z, and the depth goes from 0 to 1.
     *
     * With `bottom` below `top` y goes up. For pixels the callers pass the height as `bottom` and 0 as `top`.
     * @param left    Left edge of what is seen.
     * @param right   Right edge.
     * @param bottom  Lower edge.
     * @param top     Upper edge.
     * @param nearZ   Distance where the depth is 0.
     * @param farZ    Distance where the depth is 1.
     * @callers ParallelView(), CTuneGameManager::UpdateFrame(), CTuneGameManager::DrawLoading(),
     *          CTuneGameManager::DrawWarmUp(), Begin2D()
     */
    void Orthographic(float left, float right, float bottom, float top, float nearZ, float farZ);
    /**
     * Becomes a perspective projection. The camera looks along -z.
     * @param fov     Angle from the lower to the upper edge of the picture, in degrees.
     * @param aspect  Width divided by height.
     * @param nearZ   Smallest distance.
     * @param farZ    Largest distance.
     * @callers PerspectiveView(), ParallelView(), SparkSet::Update()
     * @quirk The depth goes from -1 to 1 as in OpenGL, but Direct3D only shows 0 to 1. With the game's 1 and 1000
     *        everything closer than about 2 is cut off.
     */
    void Perspective(float fov, float aspect, float nearZ, float farZ);
    /**
     * Becomes the step from the projected picture (-1 to 1, y up) to pixels (y down).
     * @param x       Left edge in pixels.
     * @param y       Upper edge in pixels.
     * @param width   Width in pixels.
     * @param height  Height in pixels.
     * @callers SparkSet::Update()
     */
    void Viewport(float x, float y, float width, float height);
    /**
     * Becomes a shift.
     * @param x  To the right.
     * @param y  Up.
     * @param z  Third direction.
     */
    void Translation(float x, float y, float z);
    /**
     * Puts another matrix in front: this becomes `other * this`. A point goes through `other` first.
     * @param other  The matrix to put in front.
     */
    void Multiply(const Matrix& other);
    /**
     * Becomes its inverse, which undoes it.
     * @callers Model::Parse(), ParallelView(), SparkSet::Update()
     * @quirk If it has no inverse it becomes the unit matrix. That test looks at the wrong number when columns had to
     *        be swapped, so a few matrices that do have an inverse end the same way. One is the rotation that turns x
     *        to y, y to z and z to x.
     */
    void Invert();
    /**
     * Becomes a camera: from the stage to a space where the camera is at the origin and looks along -z.
     * @param eye     Place of the camera.
     * @param target  Point it looks at.
     * @param up      Direction that is up in the picture. Not along the line of sight.
     * @callers View()
     */
    void LookAt(const Vec3& eye, const Vec3& target, const Vec3& up);
    /**
     * Becomes a rotation around an axis: against the clock if the axis points at the viewer.
     * @param axis     Axis through the origin. Any length but 0.
     * @param radians  Angle in radians.
     * @callers Rotate(), TurnRadians()
     */
    void RotateAbout(const Vec3& axis, float radians);
    /**
     * Becomes the camera of a view, see LookAt().
     * @param view  The view.
     * @callers CTuneGameManager::UpdateFrame(), CTuneGameManager::DrawWarmUp(), StageData::Prepare(),
     *          SparkSet::Update()
     */
    void View(const ViewPoint& view);
    /**
     * Becomes a change of size.
     * @param x  Factor for x.
     * @param y  Factor for y.
     * @param z  Factor for z.
     * @param w  Factor for w. Always 1.
     */
    void Scaling(float x, float y, float z, float w);
    /**
     * Becomes a shift, see Translation(). Despite the name nothing that was there stays.
     * @param by  The shift.
     * @callers CTuneGameManager::PropMatrix()
     */
    void PlaceAt(const Vec3& by);
    /**
     * Becomes a change of size, see Scaling().
     * @param by  Factor for each direction.
     * @callers CTuneGameManager::PropMatrix()
     */
    void ScaleTo(const Vec3& by);
    // These multiply onto the current matrix.
    /**
     * Puts a change of size in front, see Multiply() and Scaling(). Does nothing if all factors are 1.
     * @param x  Factor for x.
     * @param y  Factor for y.
     * @param z  Factor for z.
     * @param w  Factor for w.
     * @callers Sprite::Draw()
     */
    void Stretch(float x, float y, float z, float w);
    /**
     * Puts a shift in front, see Multiply() and Translation(). Does nothing if all are 0.
     * @param x  To the right.
     * @param y  Up.
     * @param z  Third direction.
     * @callers Sprite::Draw()
     */
    void Move(float x, float y, float z);
    /**
     * Puts a rotation in front, see Multiply() and Rotate(). Does nothing for 0.
     * @param axis     Axis through the origin. Any length but 0.
     * @param degrees  Angle in degrees.
     * @callers Sprite::Draw()
     */
    void Turn(const Vec3& axis, float degrees);
    /**
     * Puts a rotation in front, see Multiply() and RotateAbout(). Does nothing for 0.
     * @param axis     Axis through the origin. Any length but 0.
     * @param radians  Angle in radians.
     * @callers Avatar::Draw()
     */
    void TurnRadians(const Vec3& axis, float radians);
};

/**
 * Converts an angle.
 * @param radians  Angle in radians.
 * @return Degrees.
 * @callers AngleOf(), CosineRadians(), SineRadians()
 */
float ToDegrees(float radians);
/**
 * Converts an angle.
 * @param degrees  Angle in degrees.
 * @return Radians.
 * @callers Rotation::ToMatrix(), Matrix::Perspective()
 */
float ToRadians(float degrees);
/**
 * The angle of a direction in a plane, as `atan2`.
 * @param y  Second number of the direction.
 * @param x  First number. The angle is 0 along this axis.
 * @return Degrees, from -180 to 180.
 * @callers Rotation::FromDirection()
 */
float AngleOf(float y, float x);
/**
 * Sine from the table `kSine`. Exact to 1/8 degree, the rest of the angle is cut off.
 * @param degrees  Angle in degrees, any size.
 * @return -1 to 1.
 * @callers CosineOf(), SineRadians()
 */
float SineOf(float degrees);
/**
 * Cosine from the table, see SineOf().
 * @param degrees  Angle in degrees, any size.
 * @return -1 to 1.
 * @callers CosineRadians()
 */
float CosineOf(float degrees);
/**
 * Cosine from the table, see SineOf(). Only as exact as 1/8 degree.
 * @param radians  Angle in radians, any size.
 * @return -1 to 1.
 */
float CosineRadians(float radians);
/**
 * Sine from the table, see SineOf(). Only as exact as 1/8 degree.
 * @param radians  Angle in radians, any size.
 * @return -1 to 1.
 */
float SineRadians(float radians);

// projection.cpp
/** Width of the picture in pixels. The engine's, our program answers 720 (`port/flow/screen.cpp`). */
// EXTERN: GC471 0x00452fa0
int ScreenWidth();
/** Height of the picture in pixels. The engine's, our program answers 1280 (`port/flow/screen.cpp`). */
// EXTERN: GC471 0x00452fb0
int ScreenHeight();
/**
 * The perspective projection of the stage: 75 degrees from the lower to the upper edge, depth 1 to 1000.
 * @param view  Not used.
 * @param zoom  Factor for the angle. More than 1 shows more, so everything gets smaller.
 * @return The projection, see Matrix::Perspective().
 * @callers Projection()
 */
Matrix PerspectiveView(const ViewPoint& view, float zoom);
/**
 * The parallel projection of the stage. What is as far away as the target has the same size as in PerspectiveView().
 * @param view  The camera. Only the distance from eye to target counts.
 * @param zoom  Factor for the angle, as in PerspectiveView().
 * @return The projection, see Matrix::Orthographic(). Depth 1 to 1000.
 * @callers Projection()
 */
Matrix ParallelView(const ViewPoint& view, float zoom);
/**
 * The projection that a view asks for.
 * @param view  ViewPoint::parallel of 1 or more gives PerspectiveView(), 0 or less ParallelView(). Between them both
 *              matrices are mixed, with the third power of that number as the share of the perspective.
 * @param zoom  Factor for the angle, as in PerspectiveView(). The game always passes 1.
 * @return The projection, before the items MIRROR and REVERSE.
 * @callers CTuneGameManager::UpdateFrame(), StageData::Prepare()
 */
Matrix Projection(const ViewPoint& view, float zoom);
/**
 * Where a point of the stage appears in the picture. Only used for the directions of slides.
 *
 * Divides by the size of the depth without its sign. So a point behind the camera is not mirrored.
 * @param point       Point in the stage.
 * @param projection  The projection.
 * @param view        The camera.
 * @return x in pixels from the left, y in pixels from the **lower** edge, z the depth of the projection.
 * @callers StageData::Prepare()
 */
Vec3 ToScreen(const Vec3& point, const Matrix& projection, const Matrix& view);
