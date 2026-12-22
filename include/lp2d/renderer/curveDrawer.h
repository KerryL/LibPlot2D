/*=============================================================================
                                   LibPlot2D
                       Copyright Kerry R. Loux 2011-2016

                  This code is licensed under the GPLv2 License
                    (http://opensource.org/licenses/GPL-2.0).
=============================================================================*/

// File:  curveDrawer.h
// Date:  12/22/2026
// Auth:  K. Loux
// Desc:  Draws anti-aliased curves and markers.

#ifndef CURVE_DRAWER_H_
#define CURVE_DRAWER_H_

// Local headers
#include "lp2d/renderer/color.h"

// Standard C++ headers
#include <string>

namespace LibPlot2D
{

// Local forward declarations
class RenderWindow;

/// Class for drawing smooth curves.
///
/// Each curve is drawn in two steps.  First, the fraction of each pixel that
/// is covered by the curve is written to an off-screen buffer, keeping only
/// the largest value for each pixel.  Then the curve's color is blended with
/// the scene once, using the stored coverage.  This way, edges stay smooth and
/// transparent colors stay uniform regardless of how many segments overlap.
///
/// All dimensions and positions are in pixels, measured from the lower left
/// corner of the window.
class CurveDrawer
{
public:
	/// Constructor.
	///
	/// \param renderWindow The window in which curves are drawn.
	explicit CurveDrawer(RenderWindow& renderWindow);

	CurveDrawer(const CurveDrawer&) = delete;
	CurveDrawer& operator=(const CurveDrawer&) = delete;

	/// Structure describing a rectangular region of the window.
	struct Area
	{
		int left;///< Left-most column.
		int bottom;///< Bottom-most row.
		int width;///< Number of columns.
		int height;///< Number of rows.
	};

	/// Structure for converting from buffered values to pixels.
	struct Transform
	{
		float xScale;///< Pixels per unit of buffered x-value.
		float yScale;///< Pixels per unit of buffered y-value.
		float xOffset;///< Pixel location where the buffered x-value is zero.
		float yOffset;///< Pixel location where the buffered y-value is zero.
	};

	/// Value to use in vertex buffers in place of points which cannot be
	/// drawn.  Segments that use such a point are omitted.
	static const float mInvalidPoint;

	/// Prepares to draw a curve.  Must be paired with a call to End().
	///
	/// \param area Region to which drawing is limited.
	void Begin(const Area& area);

	/// Describes the layout of line segments in the currently bound vertex
	/// buffer to the currently bound vertex array.  Each segment requires the
	/// x and y values for both ends, all stored as floats.
	///
	/// \param stride Number of bytes between the starts of adjacent segments.
	static void SetSegmentLayout(const unsigned int& stride);

	/// Draws line segments having round ends.
	///
	/// \param vertexArray Vertex array describing the segments.
	/// \param count       Number of segments.
	/// \param transform   Conversion from buffered values to pixels.
	/// \param width       Width of the line.
	void DrawSegments(const unsigned int& vertexArray, const unsigned int& count,
		const Transform& transform, const double& width);

	/// Draws a square marker at the start of each segment.
	///
	/// \param vertexArray Vertex array describing the segments.
	/// \param count       Number of markers.
	/// \param transform   Conversion from buffered values to pixels.
	/// \param size        Length of the sides of the markers.
	void DrawMarkers(const unsigned int& vertexArray, const unsigned int& count,
		const Transform& transform, const double& size);

	/// Blends everything drawn since the call to Begin() with the scene.
	///
	/// \param color Color of the curve.
	void End(const Color& color);

	/// Releases the OpenGL objects owned by this.  The associated context must
	/// be current.
	void FreeOpenGLObjects();

private:
	static const std::string mCoverageVertexShader;
	static const std::string mCoverageFragmentShader;
	static const std::string mBlendVertexShader;
	static const std::string mBlendFragmentShader;

	static const std::string mTransformName;
	static const std::string mHalfWidthName;
	static const std::string mMarkersName;
	static const std::string mColorName;
	static const std::string mCoverageName;

	RenderWindow& mRenderWindow;

	bool mInitialized = false;
	unsigned int mCoverageProgram = 0;
	unsigned int mBlendProgram = 0;

	unsigned int mFrameBuffer = 0;
	unsigned int mTexture = 0;
	unsigned int mEmptyVertexArray = 0;
	int mWidth = 0;
	int mHeight = 0;

	int mSceneFrameBuffer = 0;

	void Initialize();
	void UpdateBufferSize();
	void Draw(const unsigned int& vertexArray, const unsigned int& count,
		const Transform& transform, const double& halfWidth, const bool& markers);
};

}// namespace LibPlot2D

#endif// CURVE_DRAWER_H_
