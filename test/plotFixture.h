/*=============================================================================
                                   LibPlot2D
                       Copyright Kerry R. Loux 2011-2016

                  This code is licensed under the GPLv2 License
                    (http://opensource.org/licenses/GPL-2.0).
=============================================================================*/

// File:  plotFixture.h
// Date:  12/22/2026
// Auth:  K. Loux
// Desc:  Window containing a plot (and optionally a grid) for use by the tests.

#ifndef PLOT_FIXTURE_H_
#define PLOT_FIXTURE_H_

// LibPlot2D headers
#include "lp2d/gui/guiInterface.h"
#include "lp2d/gui/plotListGrid.h"
#include "lp2d/renderer/plotRenderer.h"
#include "lp2d/utilities/dataset2D.h"

// wxWidgets headers
#include <wx/wx.h>

// Standard C++ headers
#include <map>
#include <memory>
#include <vector>

/// Answers dialogs, so tests never wait for the user.  Any dialog without an
/// answer is cancelled.
class DialogAnswers
{
public:
	static wxString fileName;///< Response to file dialogs (cancelled if empty).
	static wxString text;///< Response to text entry dialogs (cancelled if empty).
	static bool acceptOthers;///< True to press OK in all other dialogs.
	static wxArrayString messages;///< Text of all message boxes.

	/// Prevents dialogs from being shown.  Must be called before running any tests.
	static void Install();

	static void Reset();
};

/// Window with a plot.
class PlotFixture
{
public:
	explicit PlotFixture(const bool& withGrid = true);
	~PlotFixture();

	wxFrame* frame;
	std::unique_ptr<LibPlot2D::GuiInterface> gui;
	LibPlot2D::PlotRenderer* renderer;
	LibPlot2D::PlotListGrid* grid = nullptr;
	int renderCount = 0;

	void AddLine(const wxString& name, const double& x1, const double& y1,
		const double& x2, const double& y2);
	void Resize(const int& width, const int& height);
	void ProcessEvents();
	wxImage GetImage();

	wxString GetCell(const unsigned int& curve,
		const LibPlot2D::PlotListGrid::Column& column) const;
	/// Does what happens when a user types a value in a cell.
	void EditCell(const unsigned int& curve,
		const LibPlot2D::PlotListGrid::Column& column, const wxString& value);
	/// Does what happens when a user clicks on a cell.
	void ClickCell(const unsigned int& curve,
		const LibPlot2D::PlotListGrid::Column& column);
	/// Gets the row numbers for the specified curve.
	static wxArrayInt Rows(const unsigned int& curve);
};

std::unique_ptr<LibPlot2D::Dataset2D> MakeDataset(
	const std::vector<double>& x, const std::vector<double>& y);

/// Counts pixels that match a color.
int CountPixels(const wxImage& image, const LibPlot2D::Color& color);

#endif// PLOT_FIXTURE_H_
