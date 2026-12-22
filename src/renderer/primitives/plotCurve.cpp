/*=============================================================================
                                   LibPlot2D
                       Copyright Kerry R. Loux 2011-2016

                  This code is licensed under the GPLv2 License
                    (http://opensource.org/licenses/GPL-2.0).
=============================================================================*/

// File:  plotCurve.cpp
// Date:  5/2/2011
// Auth:  K. Loux
// Desc:  Derived from Primitive for creating data curves on a plot.

// GLEW headers
#include <GL/glew.h>

// Local headers
#include "lp2d/renderer/primitives/plotCurve.h"
#include "lp2d/renderer/renderWindow.h"
#include "lp2d/renderer/plotRenderer.h"
#include "lp2d/renderer/primitives/axis.h"
#include "lp2d/utilities/dataset2D.h"
#include "lp2d/utilities/math/plotMath.h"

// Standard C++ headers
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <numeric>

namespace LibPlot2D
{

//=============================================================================
// Class:			PlotCurve
// Function:		Constant declarations
//
// Description:		Constant declarations for PlotCurve class.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
const double PlotCurve::mMaxBufferedExtent(262144.0);

//=============================================================================
// Class:			PlotCurve
// Function:		PlotCurve
//
// Description:		Constructor for the PlotCurve class.
//
// Input Arguments:
//		renderWindow	= RenderWindow* pointing to the object that owns this
//		data			= const Dataset2D&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
PlotCurve::PlotCurve(RenderWindow &renderWindow, const Dataset2D& data)
	: Primitive(renderWindow), mData(data)
{
	// First one for all points, others for the visible lines and markers when zoomed in too far to use the first
	mBufferInfo.resize(3);
}

//=============================================================================
// Class:			PlotCurve
// Function:		PlotCurve
//
// Description:		Copy constructor for the PlotCurve class.
//
// Input Arguments:
//		plotCurve	= const PlotCurve& to copy to this object
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
PlotCurve::PlotCurve(const PlotCurve &plotCurve) : Primitive(plotCurve),
	mData(plotCurve.mData)
{
	mBufferInfo.resize(3);
	*this = plotCurve;
}

//=============================================================================
// Class:			PlotCurve
// Function:		Update
//
// Description:		Updates the GL buffers associated with this object.
//
// Input Arguments:
//		i	= const unsigned int&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void PlotCurve::Update(const unsigned int& i)
{
	mBufferInfo[i].vertexCountModified = false;
	if (i > 0)
		return;// Others depend on the visible range and are updated as they are drawn

	// This is called for any change to the plot, but the data itself rarely changes
	const auto hash(ComputeDataHash());
	if (mBuffered && hash == mBufferedHash
		&& mBufferedXLogarithmic == mXAxis->IsLogarithmic()
		&& mBufferedYLogarithmic == mYAxis->IsLogarithmic())
		return;

	mBufferedHash = hash;
	mBufferedXLogarithmic = mXAxis->IsLogarithmic();
	mBufferedYLogarithmic = mYAxis->IsLogarithmic();
	BufferPoints();
	mBuffered = true;
}

//=============================================================================
// Class:			PlotCurve
// Function:		ComputeDataHash
//
// Description:		Computes a value which identifies the current contents of the
//					data set.  The owner of the data can modify it at any time
//					without notifying us, so we can't rely on being told.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		unsigned long long
//
//=============================================================================
unsigned long long PlotCurve::ComputeDataHash() const
{
	// Independent lanes allow this to run about as fast as memory can be read
	const unsigned int laneCount(8);
	const std::uint64_t prime(0x100000001B3ULL);
	std::uint64_t lanes[laneCount];
	std::iota(lanes, lanes + laneCount, mData.GetNumberOfPoints());

	for (const auto* values : {&mData.GetX(), &mData.GetY()})
	{
		std::uint64_t bits[laneCount] = {};
		const size_t size(values->size());
		size_t i;
		for (i = 0; i + laneCount <= size; i += laneCount)
		{
			std::memcpy(bits, values->data() + i, sizeof(bits));
			for (unsigned int j = 0; j < laneCount; ++j)
				lanes[j] = lanes[j] * prime + bits[j];
		}

		for (; i < size; ++i)
		{
			std::memcpy(bits, values->data() + i, sizeof(bits[0]));
			lanes[i % laneCount] = lanes[i % laneCount] * prime + bits[0];
		}
	}

	std::uint64_t hash(0);
	for (const auto& lane : lanes)
		hash = (hash ^ (lane >> 32) ^ lane) * prime;

	return hash;
}

//=============================================================================
// Class:			PlotCurve
// Function:		BufferPoints
//
// Description:		Normalizes the data and sends it to the graphics card.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void PlotCurve::BufferPoints()
{
	const auto xScaling(mBufferedXLogarithmic ? PlotRenderer::DoLogarithmicScale : PlotRenderer::DoLineaerScale);
	const auto yScaling(mBufferedYLogarithmic ? PlotRenderer::DoLogarithmicScale : PlotRenderer::DoLineaerScale);
	const auto& xData(mData.GetX());
	const auto& yData(mData.GetY());
	const size_t count(mData.GetNumberOfPoints());

	std::vector<std::pair<double, double>> points(count);
	double xMin(0.0), xMax(0.0), yMin(0.0), yMax(0.0);
	mHaveValidPoints = false;
	mXIsSorted = true;
	size_t i;
	for (i = 0; i < count; ++i)
	{
		const double x(xScaling(xData[i]));
		const double y(yScaling(yData[i]));
		points[i] = std::make_pair(x, y);

		if (!std::isfinite(x) || (i > 0 && !(x >= points[i - 1].first)))
			mXIsSorted = false;

		if (!std::isfinite(x) || !std::isfinite(y))
			continue;

		if (!mHaveValidPoints)
		{
			xMin = xMax = x;
			yMin = yMax = y;
			mHaveValidPoints = true;
		}

		xMin = std::min(xMin, x);
		xMax = std::max(xMax, x);
		yMin = std::min(yMin, y);
		yMax = std::max(yMax, y);
	}

	mXRange.center = 0.5 * xMin + 0.5 * xMax;
	mXRange.halfSpan = 0.5 * xMax - 0.5 * xMin;
	mYRange.center = 0.5 * yMin + 0.5 * yMax;
	mYRange.halfSpan = 0.5 * yMax - 0.5 * yMin;

	const auto normalize([](const double& value, const Range& range)
	{
		return range.halfSpan > 0.0 ? static_cast<float>((value - range.center) / range.halfSpan) : 0.0f;
	});

	// Extra (invalid) point allows the last real point to be the start of a segment
	std::vector<float> vertices(2 * (count + 1), CurveDrawer::mInvalidPoint);
	for (i = 0; i < count; ++i)
	{
		if (!std::isfinite(points[i].first) || !std::isfinite(points[i].second))
			continue;

		vertices[2 * i] = normalize(points[i].first, mXRange);
		vertices[2 * i + 1] = normalize(points[i].second, mYRange);
	}

	mBufferInfo[0].GetOpenGLIndices();
	mBufferInfo[0].vertexCount = count;
	glBindVertexArray(mBufferInfo[0].GetVertexArrayIndex());
	glBindBuffer(GL_ARRAY_BUFFER, mBufferInfo[0].GetVertexBufferIndex());
	glBufferData(GL_ARRAY_BUFFER, sizeof(GLfloat) * vertices.size(), vertices.data(), GL_STATIC_DRAW);
	CurveDrawer::SetSegmentLayout(2 * sizeof(GLfloat));// Each segment ends where the next one begins
	glBindVertexArray(0);

	assert(!RenderWindow::GLHasError());
}

//=============================================================================
// Class:			PlotCurve
// Function:		GetPixelMap
//
// Description:		Gets the conversion from data values to pixels.
//
// Input Arguments:
//		axis	= const Axis&
//		offset	= const double&, location of the start of the axis
//		length	= const double&, length of the axis
//
// Output Arguments:
//		None
//
// Return Value:
//		PixelMap
//
//=============================================================================
PlotCurve::PixelMap PlotCurve::GetPixelMap(const Axis& axis, const double& offset,
	const double& length) const
{
	const auto scaling(axis.IsLogarithmic() ? PlotRenderer::DoLogarithmicScale : PlotRenderer::DoLineaerScale);

	// Must match the shift applied when rendering the axes and gridlines
	Eigen::Matrix4d shift(Eigen::Matrix4d::Identity());
	RenderWindow::ShiftForExactPixelization(shift);

	PixelMap map;
	map.minimum = scaling(axis.GetMinimum());
	map.scale = length / (scaling(axis.GetMaximum()) - map.minimum);
	map.offset = offset + shift(axis.IsHorizontal() ? 0 : 1, 3);
	return map;
}

//=============================================================================
// Class:			PlotCurve
// Function:		GenerateGeometry
//
// Description:		Draws the curve and markers.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void PlotCurve::GenerateGeometry()
{
	const double width(mLineSize > 0.0 ? 1.2 * mLineSize * mRenderWindow.GetDisplayScale() : 0.0);
	double markerSize(0.0);
	if (NeedsMarkersDrawn())
		markerSize = 4.0 * fabs(mMarkerSize) * mRenderWindow.GetDisplayScale();

	if (!mHaveValidPoints || (width <= 0.0 && markerSize <= 0.0))
		return;

	// Region between the axes
	const int left(mXAxis->GetAxisAtMinEnd()->GetOffsetFromWindowEdge());
	const int bottom(mXAxis->GetOffsetFromWindowEdge());
	int right, top;
	mRenderWindow.GetSize(&right, &top);
	right -= mXAxis->GetAxisAtMaxEnd()->GetOffsetFromWindowEdge();
	top -= mXAxis->GetOppositeAxis()->GetOffsetFromWindowEdge();
	if (right <= left || top <= bottom)
		return;

	const PixelMap xMap(GetPixelMap(*mXAxis, left, right - left));
	const PixelMap yMap(GetPixelMap(*mYAxis, bottom, top - bottom));
	if (!std::isfinite(xMap.minimum) || !std::isfinite(xMap.scale)
		|| !std::isfinite(yMap.minimum) || !std::isfinite(yMap.scale))
		return;

	// Only process the portion of the plot that the curve can reach
	const double margin(0.5 * std::max(width, markerSize) + 2.0);
	const double xCenter(xMap.ToPixel(mXRange.center));
	const double yCenter(yMap.ToPixel(mYRange.center));
	const double xExtent(mXRange.halfSpan * xMap.scale + margin);
	const double yExtent(mYRange.halfSpan * yMap.scale + margin);
	const auto limit([](const double& value, const int& lower, const int& upper)
	{
		return static_cast<int>(std::min(std::max(value, static_cast<double>(lower)), static_cast<double>(upper)));
	});

	CurveDrawer::Area area;
	area.left = limit(floor(xCenter - xExtent), left, right);
	area.bottom = limit(floor(yCenter - yExtent), bottom, top);
	area.width = limit(ceil(xCenter + xExtent), left, right) - area.left;
	area.height = limit(ceil(yCenter + yExtent), bottom, top) - area.bottom;
	if (area.width <= 0 || area.height <= 0)
		return;

	CurveDrawer& drawer(dynamic_cast<PlotRenderer&>(mRenderWindow).GetCurveDrawer());
	drawer.Begin(area);

	if (fabs(xCenter) + xExtent < mMaxBufferedExtent && fabs(yCenter) + yExtent < mMaxBufferedExtent)
		DrawBufferedCurve(drawer, xMap, yMap, width, markerSize);
	else
		DrawVisiblePortion(drawer, area, xMap, yMap, width, markerSize);

	drawer.End(mColor);
	assert(!RenderWindow::GLHasError());
}

//=============================================================================
// Class:			PlotCurve
// Function:		DrawBufferedCurve
//
// Description:		Draws the entire curve using the buffered points.
//
// Input Arguments:
//		drawer		= CurveDrawer&
//		xMap		= const PixelMap&
//		yMap		= const PixelMap&
//		width		= const double&
//		markerSize	= const double&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void PlotCurve::DrawBufferedCurve(CurveDrawer& drawer, const PixelMap& xMap,
	const PixelMap& yMap, const double& width, const double& markerSize)
{
	CurveDrawer::Transform transform;
	transform.xScale = static_cast<float>(mXRange.halfSpan * xMap.scale);
	transform.yScale = static_cast<float>(mYRange.halfSpan * yMap.scale);
	transform.xOffset = static_cast<float>(xMap.ToPixel(mXRange.center));
	transform.yOffset = static_cast<float>(yMap.ToPixel(mYRange.center));

	if (width > 0.0)
		drawer.DrawSegments(mBufferInfo[0].GetVertexArrayIndex(), mBufferInfo[0].vertexCount - 1, transform, width);

	if (markerSize > 0.0)
		drawer.DrawMarkers(mBufferInfo[0].GetVertexArrayIndex(), mBufferInfo[0].vertexCount, transform, markerSize);
}

//=============================================================================
// Class:			PlotCurve
// Function:		DrawVisiblePortion
//
// Description:		Draws only the visible portion of the curve.  When zoomed in
//					on a small portion of the data, single precision isn't enough
//					to locate the points, so here everything is done with double
//					precision until we have a location within the window.
//
// Input Arguments:
//		drawer		= CurveDrawer&
//		area		= const CurveDrawer::Area&
//		xMap		= const PixelMap&
//		yMap		= const PixelMap&
//		width		= const double&
//		markerSize	= const double&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void PlotCurve::DrawVisiblePortion(CurveDrawer& drawer, const CurveDrawer::Area& area,
	const PixelMap& xMap, const PixelMap& yMap, const double& width,
	const double& markerSize)
{
	const auto xScaling(mBufferedXLogarithmic ? PlotRenderer::DoLogarithmicScale : PlotRenderer::DoLineaerScale);
	const auto yScaling(mBufferedYLogarithmic ? PlotRenderer::DoLogarithmicScale : PlotRenderer::DoLineaerScale);
	const auto& xData(mData.GetX());
	const auto& yData(mData.GetY());

	// Cut segments far enough outside of the area that the cut ends aren't visible
	const double margin(0.5 * std::max(width, markerSize) + 2.0);
	const double left(area.left - margin);
	const double bottom(area.bottom - margin);
	const double right(area.left + area.width + margin);
	const double top(area.bottom + area.height + margin);

	size_t first(0);
	size_t last(xData.size());
	if (mXIsSorted)
	{
		const auto start(std::partition_point(xData.begin(), xData.end(), [&](const double& x)
		{
			return xMap.ToPixel(xScaling(x)) < left;
		}));
		const auto end(std::partition_point(start, xData.end(), [&](const double& x)
		{
			return xMap.ToPixel(xScaling(x)) <= right;
		}));

		// Include the points just outside of the range
		first = start - xData.begin();
		if (first > 0)
			--first;
		last = std::min<size_t>(end - xData.begin() + 1, xData.size());
	}

	auto& lines(mBufferInfo[1].vertexBuffer);
	auto& markers(mBufferInfo[2].vertexBuffer);
	lines.clear();
	markers.clear();

	double xPrevious(0.0), yPrevious(0.0);
	bool previousIsValid(false);
	for (size_t i = first; i < last; ++i)
	{
		const double x(xMap.ToPixel(xScaling(xData[i])));
		const double y(yMap.ToPixel(yScaling(yData[i])));
		const bool isValid(std::isfinite(x) && std::isfinite(y));

		if (isValid && markerSize > 0.0 && x >= left && x <= right && y >= bottom && y <= top)
			markers.insert(markers.end(), {static_cast<float>(x), static_cast<float>(y), 0.0f, 0.0f});

		if (isValid && previousIsValid && width > 0.0)
		{
			double x1(xPrevious), y1(yPrevious), x2(x), y2(y);
			if (ClipSegment(x1, y1, x2, y2, left, bottom, right, top))
				lines.insert(lines.end(), {static_cast<float>(x1), static_cast<float>(y1),
					static_cast<float>(x2), static_cast<float>(y2)});
		}

		xPrevious = x;
		yPrevious = y;
		previousIsValid = isValid;
	}

	DrawTemporary(drawer, mBufferInfo[1], width, false);
	DrawTemporary(drawer, mBufferInfo[2], markerSize, true);
}

//=============================================================================
// Class:			PlotCurve
// Function:		DrawTemporary
//
// Description:		Draws segments or markers whose locations are in pixels.
//
// Input Arguments:
//		drawer	= CurveDrawer&
//		buffer	= BufferInfo&
//		size	= const double&, line width or marker size
//		markers	= const bool&
//
// Output Arguments:
//		None
//
// Return Value:
//		None
//
//=============================================================================
void PlotCurve::DrawTemporary(CurveDrawer& drawer, BufferInfo& buffer,
	const double& size, const bool& markers)
{
	const unsigned int valuesPerSegment(4);
	buffer.vertexCount = buffer.vertexBuffer.size() / valuesPerSegment;
	if (buffer.vertexCount == 0)
		return;

	// Locations are divided by this so they can't be mistaken for invalid points
	const float scale(65536.0f);
	for (auto& v : buffer.vertexBuffer)
		v /= scale;

	buffer.GetOpenGLIndices();
	glBindVertexArray(buffer.GetVertexArrayIndex());
	glBindBuffer(GL_ARRAY_BUFFER, buffer.GetVertexBufferIndex());
	glBufferData(GL_ARRAY_BUFFER, sizeof(GLfloat) * buffer.vertexBuffer.size(),
		buffer.vertexBuffer.data(), GL_STREAM_DRAW);
	CurveDrawer::SetSegmentLayout(valuesPerSegment * sizeof(GLfloat));
	glBindVertexArray(0);

	const CurveDrawer::Transform transform{scale, scale, 0.0f, 0.0f};
	if (markers)
		drawer.DrawMarkers(buffer.GetVertexArrayIndex(), buffer.vertexCount, transform, size);
	else
		drawer.DrawSegments(buffer.GetVertexArrayIndex(), buffer.vertexCount, transform, size);
}

//=============================================================================
// Class:			PlotCurve
// Function:		ClipSegment
//
// Description:		Removes the portion of a segment which is outside of the
//					specified rectangle.
//
// Input Arguments:
//		x1		= double&
//		y1		= double&
//		x2		= double&
//		y2		= double&
//		left	= const double&
//		bottom	= const double&
//		right	= const double&
//		top		= const double&
//
// Output Arguments:
//		None
//
// Return Value:
//		bool, true if any part of the segment is within the rectangle
//
//=============================================================================
bool PlotCurve::ClipSegment(double& x1, double& y1, double& x2, double& y2,
	const double& left, const double& bottom, const double& right, const double& top)
{
	// Parameters for the portion inside, from 0 at the first point to 1 at the second
	double start(0.0);
	double end(1.0);
	const double dx(x2 - x1);
	const double dy(y2 - y1);

	const auto clip([&start, &end](const double& distance, const double& change)
	{
		// distance is to the inside of the edge from the first point, change is along the segment
		if (change == 0.0)
			return distance >= 0.0;

		const double crossing(-distance / change);
		if (change > 0.0)
			start = std::max(start, crossing);
		else
			end = std::min(end, crossing);
		return start <= end;
	});

	if (!clip(x1 - left, dx) || !clip(right - x1, -dx) || !clip(y1 - bottom, dy) || !clip(top - y1, -dy))
		return false;

	// Work from the original end that is nearest to each cut to preserve accuracy
	const double xStart(x1), yStart(y1), xEnd(x2), yEnd(y2);
	const auto interpolate([](const double& a, const double& b, const double& change, const double& t)
	{
		return t < 0.5 ? a + change * t : b - change * (1.0 - t);
	});

	x1 = interpolate(xStart, xEnd, dx, start);
	y1 = interpolate(yStart, yEnd, dy, start);
	x2 = interpolate(xStart, xEnd, dx, end);
	y2 = interpolate(yStart, yEnd, dy, end);
	return true;
}

//=============================================================================
// Class:			PlotCurve
// Function:		HasValidParameters
//
// Description:		Checks to see if the information about this object is
//					valid and complete (gives permission to create the object).
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		bool, true for OK to draw, false otherwise
//
//=============================================================================
bool PlotCurve::HasValidParameters()
{
	if (mXAxis != nullptr && mYAxis != nullptr && mData.GetNumberOfPoints() > 1)
	{
		if (mXAxis->IsHorizontal() && !mYAxis->IsHorizontal())
			return true;
	}

	return false;
}

//=============================================================================
// Class:			PlotCurve
// Function:		operator=
//
// Description:		Assignment operator for PlotCurve class.
//
// Input Arguments:
//		plotCurve	= const PlotCurve& to assign to this object
//
// Output Arguments:
//		None
//
// Return Value:
//		PlotCurve&, reference to this object
//
//=============================================================================
PlotCurve& PlotCurve::operator=(const PlotCurve &plotCurve)
{
	if (this == &plotCurve)
		return *this;

	this->Primitive::operator=(plotCurve);

	return *this;
}

//=============================================================================
// Class:			PlotCurve
// Function:		RangeIsSmall
//
// Description:		Determines if the range is small enough to warrant
//					drawing the point markers.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		bool
//
//=============================================================================
bool PlotCurve::RangeIsSmall() const
{
	if (mData.GetNumberOfPoints() < 2)
		return false;

	switch (XRangeIsSmall())
	{
	case RangeSize::Small:
		return true;

	case RangeSize::Large:
		return false;

	default:
	case RangeSize::Undetermined:
		break;
	}

	return YRangeIsSmall() == RangeSize::Small;
}

//=============================================================================
// Class:			PlotCurve
// Function:		XRangeIsSmall
//
// Description:		Determines if the x-range is small enough to warrant
//					drawing the point markers.  A "small enough range" is
//					one where there are less than some number of pixels in the
//					x-direction between points (on average).
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		PlotCurve::RangeSize
//
//=============================================================================
PlotCurve::RangeSize PlotCurve::XRangeIsSmall() const
{
	const double period(fabs(mData.GetX()[1] - mData.GetX()[0]));
	if (period == 0.0 || !PlotMath::IsValid(period))
		return RangeSize::Undetermined;

	const unsigned int points(static_cast<unsigned int>(
		floor((mXAxis->GetMaximum() - mXAxis->GetMinimum()) / period)));
	if (points == 0)
		return RangeSize::Small;

	const unsigned int spacing((mRenderWindow.GetSize().GetWidth()
		- mXAxis->GetAxisAtMaxEnd()->GetOffsetFromWindowEdge()
		- mXAxis->GetAxisAtMinEnd()->GetOffsetFromWindowEdge()) / points);

	if (spacing > 7 * mRenderWindow.GetDisplayScale())
		return RangeSize::Small;

	return RangeSize::Large;
}

//=============================================================================
// Class:			PlotCurve
// Function:		YRangeIsSmall
//
// Description:		Determines if the y-range is small enough to warrant
//					drawing the point markers.  A "small enough range" is
//					one where there are less than some number of pixels in the
//					y-direction between points (on average).
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		PlotCurve::RangeSize
//
//=============================================================================
PlotCurve::RangeSize PlotCurve::YRangeIsSmall() const
{
	const double period(fabs(mData.GetY()[1] - mData.GetY()[0]));
	if (period == 0.0 || !PlotMath::IsValid(period))
		return RangeSize::Undetermined;

	const unsigned int points(static_cast<unsigned int>(floor(
		(mYAxis->GetMaximum() - mYAxis->GetMinimum()) / period)));
	if (points == 0)
		return RangeSize::Small;

	const unsigned int spacing((mRenderWindow.GetSize().GetHeight()
		- mYAxis->GetAxisAtMaxEnd()->GetOffsetFromWindowEdge()
		- mYAxis->GetAxisAtMinEnd()->GetOffsetFromWindowEdge()) / points);

	if (spacing > 7 * mRenderWindow.GetDisplayScale())
		return RangeSize::Small;

	return RangeSize::Large;
}

//=============================================================================
// Class:			PlotCurve
// Function:		NeedsMarkersDrawn
//
// Description:		Determines if we should draw plot markers.
//
// Input Arguments:
//		None
//
// Output Arguments:
//		None
//
// Return Value:
//		bool
//
//=============================================================================
bool PlotCurve::NeedsMarkersDrawn() const
{
	return mMarkerSize > 0 || (mMarkerSize < 0 && RangeIsSmall());
}

}// namespace LibPlot2D
