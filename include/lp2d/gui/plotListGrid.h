/*=============================================================================
                                   LibPlot2D
                       Copyright Kerry R. Loux 2011-2016

                  This code is licensed under the GPLv2 License
                    (http://opensource.org/licenses/GPL-2.0).
=============================================================================*/

// File:  plotListGrid.h
// Date:  12/9/2016
// Auth:  K. Loux
// Desc:  Derived from wxGrid, this class displays information about plot
//        curves and provides an interface (via right-clicks) for users to
//        modify and perform actions on curves.

#ifndef PLOT_LIST_GRID_H_
#define PLOT_LIST_GRID_H_

// wxWidgets headers
#include <wx/wx.h>
#include <wx/grid.h>

// Local headers
#include "lp2d/model/plotModel.h"
#include "lp2d/utilities/signals/curveFit.h"

namespace LibPlot2D
{

// Local forward declarations
class GuiInterface;

/// Class for displaying information about plot curves and providing a
/// context-menu interface to additional plotting functions.
class PlotListGrid : public wxGrid, public PlotModel::Observer
{
public:
	/// Constructor.
	///
	/// \param guiInterface Reference to the programatic plot interface.
	/// \param parent       Pointer to the window that owns this.
	/// \param id           Id for the window.
	PlotListGrid(GuiInterface& guiInterface, wxWindow* parent,
		wxWindowID id = wxID_ANY);
	~PlotListGrid() = default;

	/// Displays the values of the curves at the cursors.
	///
	/// \param leftVisible  True if the left cursor is visible in the plot area.
	/// \param rightVisible True if the right cursor is visible in the plot area.
	/// \param leftValue    X-value of the left cursor.
	/// \param rightValue   X-value of the right cursor.
	void UpdateCursorValues(const bool& leftVisible, const bool& rightVisible,
		const double& leftValue, const double& rightValue);

	/// Enumeration of columns contained within the grid.
	enum class Column
	{
		Name = 0,
		Color,
		LineSize,
		MarkerSize,
		LeftCursor,
		RightCursor,
		Difference,
		Visible,
		RightAxis,

		Count
	};

private:
	GuiInterface& mGuiInterface;

	// The first row is for the X data, so the row numbers are offset from the
	// curve indices.  This is the only class that needs to know this.
	static int GetRow(const unsigned int& curve) { return static_cast<int>(curve) + 1; }
	static unsigned int GetCurve(const int& row) { return static_cast<unsigned int>(row - 1); }

	// PlotModel::Observer methods
	void CurveAdded(const unsigned int& index) override;
	void CurveRemoved(const unsigned int& index) override;
	void CurveChanged(const unsigned int& index) override;
	void AxesChanged() override;
	void UpdateFinished() override;

	bool mRowsAdded = false;
	bool mRowsRemoved = false;
	bool mRefreshPending = false;
	bool mCursorValuesShown = false;

	void AddTimeRow();
	void AddDataRow(const unsigned int& curve);
	void UpdateDataRow(const unsigned int& curve);
	void UpdateSingleCursorValue(const int& row, const double& value,
		const Column& column, const bool& isVisible);

	void CreateGridContextMenu(const wxPoint& position,
		const unsigned int& row);

	// The event IDs
	enum EventIDs
	{
		idContextAddMathChannel = wxID_HIGHEST + 100,
		idContextFRF,

		idContextCreateSignal,

		idContextSetTimeUnits,
		idContextPlotDerivative,
		idContextPlotIntegral,
		idContextPlotRMS,
		idContextPlotFFT,
		idContextTimeShift,
		idContextScaleXData,
		idContextUnwrap,
		idContextWrap,
		idContextBitMask,

		idContextFilter,
		idContextFitCurve,

		idContextRemoveCurve,
		idContextHideAllCurves
	};

	// Grid events
	void GridRightClickEvent(wxGridEvent &event);
	void GridDoubleClickEvent(wxGridEvent &event);
	void GridLeftClickEvent(wxGridEvent &event);
	void GridCellChangeEvent(wxGridEvent &event);
	void GridLabelRightClickEvent(wxGridEvent &event);

	// Context menu events
	void ContextAddMathChannelEvent(wxCommandEvent &event);
	void ContextFRFEvent(wxCommandEvent &event);

	void ContextCreateSignalEvent(wxCommandEvent &event);

	void ContextSetTimeUnitsEvent(wxCommandEvent &event);
	void ContextPlotDerivativeEvent(wxCommandEvent &event);
	void ContextPlotIntegralEvent(wxCommandEvent &event);
	void ContextPlotRMSEvent(wxCommandEvent &event);
	void ContextPlotFFTEvent(wxCommandEvent &event);
	void ContextTimeShiftEvent(wxCommandEvent &event);
	void ContextScaleXDataEvent(wxCommandEvent &event);
	void ContextUnwrapEvent(wxCommandEvent &event);
	void ContextWrapEvent(wxCommandEvent &event);
	void ContextBitMaskEvent(wxCommandEvent &event);

	void ContextFilterEvent(wxCommandEvent &event);
	void ContextFitCurve(wxCommandEvent &event);

	void ContextRemoveCurveEvent(wxCommandEvent &event);
	void ContextHideAllCurvesEvent(wxCommandEvent &event);

	DECLARE_EVENT_TABLE()

	void Build();

	static bool ItemIsInArray(const wxArrayInt& a, const int& item);
};

}// namespace LibPlot2D

#endif// PLOT_LIST_GRID_H_
