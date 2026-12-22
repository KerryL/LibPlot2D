/*=============================================================================
                                   LibPlot2D
                       Copyright Kerry R. Loux 2011-2016

                  This code is licensed under the GPLv2 License
                    (http://opensource.org/licenses/GPL-2.0).
=============================================================================*/

// File:  plotModel.h
// Date:  12/22/2026
// Auth:  K. Loux
// Desc:  Description of a plot (curves and their names and styles), independent of how
//        it is displayed.

#ifndef PLOT_MODEL_H_
#define PLOT_MODEL_H_

// Local headers
#include "lp2d/renderer/color.h"
#include "lp2d/utilities/dataset2D.h"
#include "lp2d/utilities/managedList.h"

// wxWidgets headers
#include <wx/string.h>

// Standard C++ headers
#include <memory>
#include <vector>

namespace LibPlot2D
{

/// Appearance of a curve.
struct CurveStyle
{
	Color color;
	double lineSize = 1.0;///< Width of the line in pixels.
	int markerSize = -1;///< Zero for no markers, negative to show markers when zoomed in.
	bool visible = true;
	bool rightAxis = false;///< True to plot against the right-hand axis.
};

/// Description of a plot.  Owns the curve data, and is the only place where
/// names and styles are stored.  Objects that display the plot are notified of
/// changes through the Observer interface.  Curves are identified by index.
class PlotModel
{
public:
	/// Interface for objects that need to know when the model changes.  Changes
	/// are always made between BeginUpdate() and EndUpdate(), so slow work can be
	/// left for UpdateFinished().  The model and its observers may be destroyed
	/// in any order.
	class Observer
	{
	public:
		Observer() = default;
		virtual ~Observer();

		Observer(const Observer&) = delete;
		Observer& operator=(const Observer&) = delete;

		/// Called after a curve is added to the end of the list.
		virtual void CurveAdded(const unsigned int& index) = 0;

		/// Called before a curve is removed.  References to the data must be
		/// released here.
		virtual void CurveRemoved(const unsigned int& index) = 0;

		/// Called after the name or style of a curve changes.
		virtual void CurveChanged(const unsigned int& index) = 0;

		/// Called after an axis label is set.
		virtual void AxesChanged() = 0;

		/// Called once after a group of changes.
		virtual void UpdateFinished() = 0;

	protected:
		/// Gets the model being observed.
		/// \returns The model, or nullptr if there isn't one (including when
		///          the model has been destroyed).
		PlotModel* GetModel() const { return mModel; }

	private:
		friend class PlotModel;
		PlotModel* mModel = nullptr;
	};

	PlotModel() = default;
	~PlotModel();

	PlotModel(const PlotModel&) = delete;
	PlotModel& operator=(const PlotModel&) = delete;

	/// Adds an object to notify.  It is told about any curves that already
	/// exist.
	///
	/// \param observer Object to notify of changes.
	void AddObserver(Observer& observer);

	/// Stops notifying an object.  This is not required before destroying it.
	///
	/// \param observer Object to remove.
	void RemoveObserver(Observer& observer);

	/// Adds a curve, using the default color for its position in the list.
	///
	/// \param data    Data for the curve.
	/// \param name    Name of the curve.
	/// \param visible Indicates if the curve is visible.
	///
	/// \returns The index of the new curve.
	unsigned int AddCurve(std::unique_ptr<const Dataset2D> data,
		const wxString& name, const bool& visible = true);

	/// Adds a curve with the specified style.
	///
	/// \param data  Data for the curve.
	/// \param name  Name of the curve.
	/// \param style Appearance of the curve.
	///
	/// \returns The index of the new curve.
	unsigned int AddCurve(std::unique_ptr<const Dataset2D> data,
		const wxString& name, const CurveStyle& style);

	/// Removes a curve and deletes its data.
	///
	/// \param index Index of the curve.
	void RemoveCurve(const unsigned int& index);

	void RemoveAllCurves();///< Removes all of the curves.

	/// \name Curve access
	/// @{

	unsigned int GetCurveCount() const { return static_cast<unsigned int>(mDatasets.GetCount()); }
	const Dataset2D& GetData(const unsigned int& index) const { return *mDatasets[index]; }
	const ManagedList<const Dataset2D>& GetDatasets() const { return mDatasets; }

	const wxString& GetName(const unsigned int& index) const { return mCurves[index].name; }
	void SetName(const unsigned int& index, const wxString& name);

	const CurveStyle& GetStyle(const unsigned int& index) const { return mCurves[index].style; }
	void SetStyle(const unsigned int& index, const CurveStyle& style);

	/// @}

	const wxString& GetXLabel() const { return mXLabel; }
	void SetXLabel(const wxString& label);

	/// \name Methods for combining changes
	/// Observers are told that the update is finished once, after the last call
	/// to EndUpdate().  Calls may be nested.
	/// @{

	void BeginUpdate() { ++mUpdateDepth; }
	void EndUpdate();
	bool UpdateInProgress() const { return mUpdateDepth > 0; }

	/// @}

	/// Gets the color assigned to new curves.
	///
	/// \param index Index of the curve.
	///
	/// \returns The color.
	static Color GetDefaultColor(const unsigned int& index);

private:
	struct Curve
	{
		wxString name;
		CurveStyle style;
	};

	// These always have the same size.  Data is kept in a separate list because
	// ExpressionTree requires a list of datasets.
	ManagedList<const Dataset2D> mDatasets;
	std::vector<Curve> mCurves;

	wxString mXLabel;

	unsigned int mUpdateDepth = 0;
	std::vector<Observer*> mObservers;
};

}// namespace LibPlot2D

#endif// PLOT_MODEL_H_
