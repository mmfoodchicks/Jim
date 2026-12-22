#pragma once
#include "CoreMinimal.h"
template<typename T> class TMatrix2x2; template<typename T> class TScale2; template<typename T> class TShear2; template<typename T> class TQuat2;
template<typename T> class TScale2
{
public:
	using FReal = T; using Vector2Type = UE::Math::TVector2<T>;
	TScale2(); explicit TScale2(T InScale); explicit TScale2(T InScaleX, T InScaleY); template<typename ArgType> explicit TScale2(const UE::Math::TVector2<ArgType>& InScale);
	template<typename ArgType> UE::Math::TVector2<ArgType> TransformPoint(const UE::Math::TVector2<ArgType>& Point) const; template<typename ArgType> UE::Math::TVector2<ArgType> TransformVector(const UE::Math::TVector2<ArgType>& Vector) const;
	TScale2 Concatenate(const TScale2& RHS) const; TScale2 Inverse() const; bool operator==(const TScale2& Other) const; const Vector2Type& GetVector() const;
private:
	Vector2Type Scale;
};
template<typename T> class TShear2
{
public:
	using FReal = T; using Vector2Type = UE::Math::TVector2<T>;
	TShear2(); explicit TShear2(T ShearX, T ShearY); template<typename VType> explicit TShear2(const UE::Math::TVector2<VType>& InShear); template<typename VType> static TShear2 FromShearAngles(const UE::Math::TVector2<VType>& InShearAngles);
	template<typename ArgType> UE::Math::TVector2<ArgType> TransformPoint(const UE::Math::TVector2<ArgType>& Point) const; template<typename ArgType> UE::Math::TVector2<ArgType> TransformVector(const UE::Math::TVector2<ArgType>& Vector) const;
	TMatrix2x2<T> Concatenate(const TShear2& RHS) const; TMatrix2x2<T> Inverse() const; bool operator==(const TShear2& Other) const; const Vector2Type& GetVector() const;
private:
	Vector2Type Shear;
};
template<typename T> class TQuat2
{
public:
	using FReal = T; using Vector2Type = UE::Math::TVector2<T>;
	TQuat2(); explicit TQuat2(T RotRadians); template<typename VType> explicit TQuat2(const UE::Math::TVector2<VType>& InRot);
	template<typename ArgType> UE::Math::TVector2<ArgType> TransformPoint(const UE::Math::TVector2<ArgType>& Point) const; template<typename ArgType> UE::Math::TVector2<ArgType> TransformVector(const UE::Math::TVector2<ArgType>& Vector) const;
	TQuat2 Concatenate(const TQuat2& RHS) const; TQuat2 Inverse() const; bool operator==(const TQuat2& Other) const; const Vector2Type& GetVector() const;
private:
	Vector2Type Rot;
};
template<typename T> class TMatrix2x2
{
public:
	using FReal = T; using Vector2Type = UE::Math::TVector2<T>;
	TMatrix2x2(); TMatrix2x2(T m00, T m01, T m10, T m11); explicit TMatrix2x2(T UniformScale); explicit TMatrix2x2(const TScale2<T>& Scale); explicit TMatrix2x2(const TShear2<T>& Shear); explicit TMatrix2x2(const TQuat2<T>& Rotation);
	template<typename ArgType> UE::Math::TVector2<ArgType> TransformPoint(const UE::Math::TVector2<ArgType>& Point) const; template<typename ArgType> UE::Math::TVector2<ArgType> TransformVector(const UE::Math::TVector2<ArgType>& Vector) const;
	TMatrix2x2 Concatenate(const TMatrix2x2& RHS) const; TMatrix2x2 Inverse() const; bool operator==(const TMatrix2x2& RHS) const; void GetMatrix(float& A, float& B, float& C, float& D) const; void GetMatrix(double& A, double& B, double& C, double& D) const; T Determinant() const; T InverseDeterminant() const; TScale2<T> GetScaleSquared() const; TScale2<T> GetScale() const; T GetRotationAngle() const; bool IsIdentity() const; bool IsNearlyIdentity(T ErrorTolerance = UE_KINDA_SMALL_NUMBER) const; void DiagnosticCheckNaN() const; bool ContainsNaN() const;
private:
	T M[2][2];
};
template<typename T> class TTransform2
{
public:
	using FReal = T; using Matrix2Type = TMatrix2x2<T>; using Vector2Type = UE::Math::TVector2<T>;
	template<typename VType = float> TTransform2(const UE::Math::TVector2<VType>& Translation = UE::Math::TVector2<VType>(0.f, 0.f)); template<typename VType = float> explicit TTransform2(T UniformScale, const UE::Math::TVector2<VType>& Translation = UE::Math::TVector2<VType>(0.f, 0.f)); template<typename VType = float> explicit TTransform2(const TScale2<T>& Scale, const UE::Math::TVector2<VType>& Translation = UE::Math::TVector2<VType>(0.f, 0.f)); template<typename VType = float> explicit TTransform2(const TShear2<T>& Shear, const UE::Math::TVector2<VType>& Translation = UE::Math::TVector2<VType>(0.f, 0.f)); template<typename VType = float> explicit TTransform2(const TQuat2<T>& Rot, const UE::Math::TVector2<VType>& Translation = UE::Math::TVector2<VType>(0.f, 0.f)); template<typename VType = float> explicit TTransform2(const TMatrix2x2<T>& Transform, const UE::Math::TVector2<VType>& Translation = UE::Math::TVector2<VType>(0.f, 0.f));
	template<typename VType> UE::Math::TVector2<VType> TransformPoint(const UE::Math::TVector2<VType>& Point) const; template<typename VType> UE::Math::TVector2<VType> TransformVector(const UE::Math::TVector2<VType>& Vector) const;
	TTransform2 Concatenate(const TTransform2& RHS) const; TTransform2 Inverse() const; bool operator==(const TTransform2& Other) const; const Matrix2Type& GetMatrix() const; const FVector2D GetTranslation() const; template<typename VType> void SetTranslation(const UE::Math::TVector2<VType>& InTrans); bool IsIdentity() const; UE::Math::TMatrix<T> To3DMatrix() const; bool ContainsNaN() const;
private:
	Matrix2Type M; Vector2Type Trans;
};
typedef TScale2<float> FScale2f; typedef TShear2<float> FShear2f; typedef TQuat2<float> FQuat2f; typedef TMatrix2x2<float> FMatrix2x2f; typedef TTransform2<float> FTransform2f;
typedef TScale2<double> FScale2d; typedef TShear2<double> FShear2d; typedef TQuat2<double> FQuat2d; typedef TMatrix2x2<double> FMatrix2x2d; typedef TTransform2<double> FTransform2d;
typedef FScale2f FScale2D; typedef FShear2f FShear2D; typedef FQuat2f FQuat2D; typedef FMatrix2x2f FMatrix2x2; typedef FTransform2f FTransform2D;
