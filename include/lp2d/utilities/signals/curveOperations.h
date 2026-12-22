/*=============================================================================
                                   LibPlot2D
                       Copyright Kerry R. Loux 2011-2016

                  This code is licensed under the GPLv2 License
                    (http://opensource.org/licenses/GPL-2.0).
=============================================================================*/

// File:  curveOperations.h
// Date:  12/22/2026
// Auth:  K. Loux
// Desc:  Creates new datasets from existing ones.

#ifndef CURVE_OPERATIONS_H_
#define CURVE_OPERATIONS_H_

// Local headers
#include "lp2d/utilities/dataset2D.h"
#include "lp2d/utilities/signals/curveFit.h"
#include "lp2d/utilities/signals/fft.h"

// wxWidgets headers
#include <wx/string.h>

// Standard C++ headers
#include <memory>
#include <string>

namespace LibPlot2D
{

/// Operations that create new curves from existing data.  These depend only on
/// the arguments, so they can be used without a plot.  Where required, the
/// X-axis factor is the number of X units per second (1000 for msec, for
/// example).
class CurveOperations
{
public:
	/// \name Methods returning the modified data
	/// @{

	static std::unique_ptr<Dataset2D> Derivative(const Dataset2D& data);
	static std::unique_ptr<Dataset2D> Integral(const Dataset2D& data);
	static std::unique_ptr<Dataset2D> RMS(const Dataset2D& data);
	static std::unique_ptr<Dataset2D> BitMask(const Dataset2D& data, const unsigned int& bit);
	static std::unique_ptr<Dataset2D> TimeShift(const Dataset2D& data, const double& shift);
	static std::unique_ptr<Dataset2D> ScaleX(const Dataset2D& data, const double& factor);
	static std::unique_ptr<Dataset2D> Unwrap(const Dataset2D& data, const double& rolloverPoint);
	static std::unique_ptr<Dataset2D> Wrap(const Dataset2D& data, const double& rolloverPoint);

	/// Gets the portion of the data with min <= X < max.
	static std::unique_ptr<Dataset2D> CropX(const Dataset2D& data, const double& min, const double& max);

	/// Applies a filter.
	///
	/// \param data        Data to filter.
	/// \param numerator   Numerator of the transfer function.
	/// \param denominator Denominator of the transfer function.
	/// \param phaseless   Indicates if the filter is applied in both directions.
	/// \param xFactor     X-axis factor.
	static std::unique_ptr<Dataset2D> ApplyFilter(const Dataset2D& data,
		const std::string& numerator, const std::string& denominator,
		const bool& phaseless, const double& xFactor);

	/// Evaluates a polynomial fit at each X value.
	///
	/// \param data      Data to fit.
	/// \param order     Order of the polynomial.
	/// \param fit [out] Description of the fit.
	static std::unique_ptr<Dataset2D> Fit(const Dataset2D& data,
		const unsigned int& order, CurveFit::PolynomialFit& fit);

	/// @}

	/// Options for computing an FFT.
	struct FFTOptions
	{
		FastFourierTransform::WindowType window = FastFourierTransform::WindowType::Hann;
		unsigned int windowSize = 0;///< Zero to use the largest possible window.
		double overlap = 0.0;
		bool subtractMean = true;
	};

	/// Computes an FFT.
	///
	/// \param data    Data to transform.
	/// \param options Options for the computation.
	/// \param xFactor X-axis factor.
	///
	/// \returns Amplitude vs. frequency in Hz.
	static std::unique_ptr<Dataset2D> FFT(const Dataset2D& data,
		const FFTOptions& options, const double& xFactor);

	/// Options for computing a frequency response.
	struct FRFOptions
	{
		unsigned int averages = 1;
		bool computePhase = false;
		bool computeCoherence = false;
		bool moduloPhase = false;
	};

	/// Results of computing a frequency response (vs. frequency in Hz).
	struct FrequencyResponse
	{
		std::unique_ptr<Dataset2D> amplitude;
		std::unique_ptr<Dataset2D> phase;///< Null unless requested.
		std::unique_ptr<Dataset2D> coherence;///< Null unless requested.
	};

	/// Computes a frequency response.
	///
	/// \param input   Stimulus.
	/// \param output  Response.
	/// \param options Options for the computation.
	/// \param xFactor X-axis factor.
	static FrequencyResponse FRF(const Dataset2D& input, const Dataset2D& output,
		const FRFOptions& options, const double& xFactor);

	/// Creates a name that includes the equation for a fit.
	///
	/// \param fit         The fit to describe.
	/// \param curveNumber Number that identifies the original curve.
	static wxString GetFitName(const CurveFit::PolynomialFit& fit, const unsigned int& curveNumber);
};

}// namespace LibPlot2D

#endif// CURVE_OPERATIONS_H_
