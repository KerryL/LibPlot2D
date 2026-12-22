/*=============================================================================
                                   LibPlot2D
                       Copyright Kerry R. Loux 2011-2016

                  This code is licensed under the GPLv2 License
                    (http://opensource.org/licenses/GPL-2.0).
=============================================================================*/

// File:  plotCurve.h
// Date:  5/2/2011
// Auth:  K. Loux
// Desc:  Derived from Primitive for creating plot curves objects.

#ifndef PLOT_CURVE_H_
#define PLOT_CURVE_H_

// Local headers
#include "lp2d/renderer/primitives/primitive.h"
#include "lp2d/utilities/managedList.h"
#include "lp2d/renderer/curveDrawer.h"

namespace LibPlot2D
{

// Local forward declarations
class Axis;
class Dataset2D;

/// Object for rendering a Dataset2D.
class PlotCurve : public Primitive
{
public:
	/// Constructor.
	///
	/// \param renderWindow The window that owns this primitive.
	/// \param data         The data associated with this curve.
	PlotCurve(RenderWindow &renderWindow, const Dataset2D& data);

	/// Copy constructor.
	///
	/// \param plotCurve Curve to copy into this.
	explicit PlotCurve(const PlotCurve &plotCurve);

	~PlotCurve() = default;

	/// Sets the width of the curve.
	///
	/// \param size Width of the curve in pixels.
	inline void SetLineSize(const double &size) { mLineSize = size; mModified = true; }

	/// Sets the size of the data marker.
	///
	/// \param size Size of the data marker.
	inline void SetMarkerSize(const double &size) { mMarkerSize = size; mModified = true; }

	/// Binds the curve to the specified x-axis.
	///
	/// \param xAxis Axis to which this curve should be bound.
	inline void BindToXAxis(Axis* xAxis) { mXAxis = xAxis; mModified = true; }

	/// Binds the curve to the specified y-axis.
	///
	/// \param yAxis Axis to which this curve should be bound.
	inline void BindToYAxis(Axis* yAxis) { mYAxis = yAxis; mModified = true; }

	/// Gets the associated y-axis.
	/// \returns The associated y-axis.
	inline Axis* GetYAxis() { return mYAxis; }

	/// Gets the data associated with this curve.
	/// \returns The data associated with this curve.
	inline const Dataset2D& GetData() const { return mData; }

	/// Assignment operator overload.
	///
	/// \param plotCurve Curve to assign to this.
	///
	/// \returns Reference to this.
	PlotCurve& operator=(const PlotCurve &plotCurve);

	/// Checks to see if this object needs (or does) have markers rendered.
	/// \returns True if markers should be drawn.
	bool NeedsMarkersDrawn() const;

protected:
	// Mandatory overloads from Primitive - for creating geometry and testing the
	// validity of this object's parameters
	bool HasValidParameters() override;
	void Update(const unsigned int& i) override;
	void GenerateGeometry() override;

private:
	// The axes with which this object is associated
	Axis *mXAxis = nullptr;
	Axis *mYAxis = nullptr;

	const Dataset2D& mData;

	double mLineSize = 1.0;
	double mMarkerSize = -1.0;

	// Data is buffered once, normalized to +/-1 over the range of the curve
	// so that large offsets (time stamps, for example) don't consume the
	// precision of the buffered values.  Panning and zooming only change the
	// transformation, which is computed with double precision.
	struct Range
	{
		double center = 0.0;
		double halfSpan = 0.0;
	};

	Range mXRange;
	Range mYRange;
	bool mXIsSorted = false;
	bool mHaveValidPoints = false;

	bool mBuffered = false;
	bool mBufferedXLogarithmic = false;
	bool mBufferedYLogarithmic = false;
	unsigned long long mBufferedHash = 0;

	void BufferPoints();
	unsigned long long ComputeDataHash() const;

	// Conversion from (scaled) data values to pixels
	struct PixelMap
	{
		double minimum;
		double scale;
		double offset;

		double ToPixel(const double& value) const { return (value - minimum) * scale + offset; }
	};

	PixelMap GetPixelMap(const Axis& axis, const double& offset, const double& length) const;

	// Limit on curve size, in pixels, for which the normalized values are
	// accurate to within a small fraction of a pixel
	static const double mMaxBufferedExtent;

	void DrawBufferedCurve(CurveDrawer& drawer, const PixelMap& xMap,
		const PixelMap& yMap, const double& width, const double& markerSize);
	void DrawVisiblePortion(CurveDrawer& drawer, const CurveDrawer::Area& area,
		const PixelMap& xMap, const PixelMap& yMap, const double& width,
		const double& markerSize);

	static bool ClipSegment(double& x1, double& y1, double& x2, double& y2,
		const double& left, const double& bottom, const double& right, const double& top);
	static void DrawTemporary(CurveDrawer& drawer, BufferInfo& buffer,
		const double& size, const bool& markers);

	enum class RangeSize
	{
		Small,
		Large,
		Undetermined
	};

	bool RangeIsSmall() const;
	RangeSize XRangeIsSmall() const;
	RangeSize YRangeIsSmall() const;
};

}// namespace LibPlot2D

#endif// PLOT_CURVE_H_
