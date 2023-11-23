#include "dynaplex/modelling/discretedist.h"
#include "dynaplex/error.h"
#include <algorithm>  //sort
#include <cmath>  //atan
#include <unordered_map>


namespace DynaPlex
{
	
	enum class DistType {
		CONSTANT,
		ZERO,
		POISSON,
		GEOMETRIC,
		CUSTOM,
		ADAN,
		UNKNOWN
	};

	int64_t DiscreteDist::DistinctValueCount() const {
		return static_cast<int64_t>( translatedPMF.size());
	}



	std::vector<DiscreteDist::QtyProb> DiscreteDist::QuantityProbabilities() const {
		std::vector<DiscreteDist::QtyProb> quantityProbabilities;
		quantityProbabilities.reserve(DistinctValueCount());
		for (auto qtyprob : *this)
		{
			quantityProbabilities.push_back(qtyprob);
		}
		return quantityProbabilities;
	}


	DiscreteDist::DiscreteDist(const DynaPlex::VarGroup& vars) 
	{
		std::string type;
		vars.Get("type", type);

		// Map from type string to the corresponding enum
		std::unordered_map<std::string, DistType> typeMap = {
			{"constant", DistType::CONSTANT},
			{"zero", DistType::ZERO},
			{"poisson", DistType::POISSON},
			{"geometric", DistType::GEOMETRIC},
			{"adan", DistType::ADAN},
			{"custom", DistType::CUSTOM}
		};

		DistType distType = typeMap.count(type) ? typeMap[type] : DistType::UNKNOWN;

		switch (distType) {
		case DistType::CONSTANT:
		{
			int64_t value;
			vars.Get("value", value);
			*this = GetConstantDist(value);
			break;
		}
		case DistType::ADAN:
		{
			double mean, stdev;
			vars.Get("mean", mean);
			vars.Get("stdev", stdev);
			*this = GetAdanDist(mean, stdev);
			break;
		}
		case DistType::ZERO:
		{
			*this = GetZeroDist();
			break;
		}

		case DistType::POISSON:
		case DistType::GEOMETRIC:
		{
			double mean;
			vars.Get("mean", mean);
			if (distType == DistType::POISSON)
				*this = GetPoissonDist(mean);
			else
				*this = GetGeometricDist(mean);
			break;
		}

		case DistType::CUSTOM:
		{
			std::vector<double> probs;
			vars.Get("probs", probs);
			
			int64_t offset;
			if (vars.HasKey("offset"))
			{
				vars.Get("offset", offset);
			}
			else
			{
				offset = 0;
			}
			*this = GetCustomDist(std::move(probs), offset);
			break;
		}

		case DistType::UNKNOWN:
		default:
		{
			// Build the error message with available distribution types using structured bindings
			std::string availableTypes = "Available distribution types are: ";
			for (const auto& [key, _] : typeMap) {
				availableTypes += key + ", ";
			}
			availableTypes = availableTypes.substr(0, availableTypes.size() - 2); // Removing trailing ", "

			throw DynaPlex::Error("DiscreteDist: Unknown type: " + type + ". " + availableTypes);
		}
		}
	}

	DiscreteDist::DiscreteDist() : min(0), translatedPMF({ 1.0 })
	{
	}

	static double PI = ::std::atan(1.0) * 4;



	DiscreteDist::Iterator::Iterator(const DiscreteDist& dist, std::size_t index)
		: dist_(dist), index_(index) {}

	DiscreteDist::QtyProb DiscreteDist::Iterator::operator*() const {
		return { dist_.Min() + static_cast<int64_t>(index_), dist_.translatedPMF[index_] };
	}

	DiscreteDist::Iterator& DiscreteDist::Iterator::operator++() {
		++index_;
		return *this;
	}

	DiscreteDist::Iterator DiscreteDist::Iterator::operator++(int) {
		Iterator tmp(*this);
		++index_;
		return tmp;
	}

	bool DiscreteDist::Iterator::operator==(const Iterator& other) const {
		return &dist_ == &other.dist_ && index_ == other.index_;
	}

	bool DiscreteDist::Iterator::operator!=(const Iterator& other) const {
		return !(*this == other);
	}

	DiscreteDist::Iterator DiscreteDist::begin() const {
		return Iterator(*this, 0);
	}

	DiscreteDist::Iterator DiscreteDist::end() const {
		return Iterator(*this, translatedPMF.size());
	}



	void DiscreteDist::Trim(std::vector<double>& ToBeTrimmed, int64_t& min)
	{   //trims the PMF to remove leading and trailing zeros and near-zeros. 
		if (!IsProbMassFunction(ToBeTrimmed))
		{
			throw DynaPlex::Error("DiscretDist: Probabilities should be nonnegative and sum to 1.0");
		}
		size_t iter = 0;
		while (ToBeTrimmed[iter] <= epsilon)
		{
			iter++;
		}
		size_t minPos = iter;

		iter = ToBeTrimmed.size() - 1;
		while (ToBeTrimmed[iter] < epsilon)
		{
			iter--;
		}
		size_t maxPos = iter;

		std::vector<double> TrimmedPMF{};
		TrimmedPMF.reserve(maxPos + 1 - minPos);

		for (size_t i = minPos; i <= maxPos; i++)
		{
			TrimmedPMF.push_back(ToBeTrimmed[i]);
		}
		min += static_cast<int64_t>(minPos);
		ToBeTrimmed = std::move(TrimmedPMF);
	}


	//Note the pass by value since we will sort..
	bool DiscreteDist::IsProbMassFunction(const std::vector<double>& PMF)
	{
		auto copy = PMF;
		//Sorts in ascending order for numerical stability.
		std::sort(copy.begin(), copy.end());
		if (copy[0] < 0.0)
		{//negative probabilities are not allowed.
			return false;
		}
		double TotalProb = 0.0;
		for (const auto& d : copy)
		{
			TotalProb += d;
		}
		return std::abs(TotalProb - 1.0) < 1e-8;
	}

	DiscreteDist DiscreteDist::Add(const DiscreteDist& other) const
	{
		int64_t minResult = this->min + other.min;
		int64_t maxResult = this->Max() + other.Max();
		std::vector<double> PMFResult(static_cast<size_t>(maxResult - minResult + 1ll), 0.0);
		for (size_t i = 0; i < translatedPMF.size(); i++)
		{
			for (size_t j = 0; j < other.translatedPMF.size(); j++)
			{
				PMFResult[i + j] += this->translatedPMF[i] * other.translatedPMF[j];
			}
		}
		Trim(PMFResult, minResult);
		return DiscreteDist(PMFResult, minResult);
	}
	DiscreteDist DiscreteDist::TakeMaximumWith(int64_t value) const
	{
		int64_t max = Max();
		if (value <= min)
		{//simply copy. 
			return DiscreteDist(translatedPMF, min);
		}
		if (value >= max)
		{
			return GetConstantDist(value);
		}
		int64_t minResult = value;
		int64_t delta = value - min;

		std::vector<double> PMFResult((max - minResult) + 1ll, 0.0);
		for (int64_t i = 0; i <= delta; i++)
		{
			PMFResult[0] += translatedPMF[i];
		}
		

		for (int64_t i = delta + 1ll; i <= max - min; i++)
		{
			PMFResult[i - delta] = translatedPMF[i];
		}
		Trim(PMFResult, minResult);
		return DiscreteDist(PMFResult, minResult);
	}
	DiscreteDist DiscreteDist::Invert() const
	{
		int64_t minResult = -Max();
		int64_t l = Max() - min;
		int64_t range = l + 1ll;//equals translaterPMF.size() converted to int64_t
		std::vector<double> PMFResult(range);

		for (int64_t i = 0; i < range; i++)
		{
			PMFResult[i] = this->translatedPMF[l - i];
		}
		//No trimming as current PMF is already trimmed.
		return DiscreteDist(PMFResult, minResult);
	}

	
	int64_t DiscreteDist::Fractile(double alpha) const
	{
		double resProb = 1.0;
		double resProbTarget = 1 - alpha;
		int64_t i;
		int64_t max = Max();
		for (i = min; i <= max; i++)
		{
			resProb -= ProbabilityAt(i);
			if (resProb < resProbTarget)
			{
				break;
			}
		}
		return i;
	}



	DiscreteDist::DiscreteDist(std::vector<double>&& TranslatedProbMF, int64_t offSet)
		: translatedPMF(std::move(TranslatedProbMF)), min(offSet)
	{	
	}

	DiscreteDist::DiscreteDist(const std::vector<double>& TranslatedProbMF, int64_t offSet)
		: translatedPMF(TranslatedProbMF), min(offSet)
	{		
	}

	DiscreteDist DiscreteDist::GetConstantDist(int64_t constant)
	{
		//all mass on single value.
		std::vector<double> PMF = { 1.0 };
		return DiscreteDist(PMF, constant);
	}

	std::vector<double> DiscreteDist::GetPoissonAdanPMF(double mean) {
		std::vector<double> pmf;
		const int kMaxIterations = (long)(mean + 7.0 + 10.0 * std::ceil(std::sqrt(mean)));; // Maximum number of iterations
		const double epsilon = 1e-10;   // Small value for comparison

		double term = std::exp(-mean);
		double sum = term;
		
		pmf.push_back(term);

		for (int k = 1; k <= kMaxIterations; ++k) {
			term *= mean / k;
			sum += term;
			pmf.push_back(term);

			if (sum >= 1.0 - epsilon) {
				break;
			}
		}

		// Normalize the PMF to ensure it sums up to 1
		for (auto& prob : pmf) {
			prob /= sum;
		}

		return pmf;
	}

	std::vector<double> DiscreteDist::GetBinomialAdanPMF(size_t k, double p)
	{
		std::vector<double> pmf(k + 1);
		std::vector<double> binomialCoefficients = DiscreteDist::GetBinomialCoefficientVector(k);

		std::vector<double> successProbs(k + 1);
		std::vector<double> failureProbs(k + 1);

		// Get the vector of p^k
		successProbs[0] = 1;
		for (size_t successIterator = 1; successIterator < k + 1; ++successIterator) {
			successProbs[successIterator] = successProbs[successIterator - 1] * p;
			//std::cout << "Success prob: "<< successIterator << " - " << successProbs[successIterator] << std::endl;
		}

		// Get the vector of (1-p)^(n-k), which is going in reverse order
		failureProbs[k] = 1;
		for (size_t failureIterator = k - 1; failureIterator > 0; --failureIterator) {
			failureProbs[failureIterator] = failureProbs[failureIterator + 1] * (1.0 - p);
			//std::cout << "Failure prob: " << failureIterator << " - " << failureProbs[failureIterator] << std::endl;
		}
		failureProbs[0] = failureProbs[1] * (1.0 - p);

		for (size_t pmfIterator = 0; pmfIterator < k + 1; ++pmfIterator) {
			pmf[pmfIterator] = binomialCoefficients[pmfIterator] * successProbs[pmfIterator] * failureProbs[pmfIterator];
			//std::cout << pmf[pmfIterator] << std::endl;
		}

		return pmf;
	}

	std::vector<double> DiscreteDist::GetNegativeBinomialAdanPMF(size_t k, double p)
	{
		std::vector<double> pmf;
		size_t negBinomialIterator = 0;
		double initialCoefficient = 1.0;
		//std::vector<double> negativeBinomialCoefficients = DiscreteDist::GetNegativeBinomialCoefficientVector(k);
		double sum = 0.0;
		double prevSum = 0.0;
		double epsilon = 1e-8;
		size_t i = 0;
		size_t unchangedSteps = 0;
		const size_t maxUnchangedSteps = 100;
		//std::cout << "k: " << k << ", p: " << p << "\n";
		while (sum < 1.0 - epsilon) {
			double result = DiscreteDist::GetNegativeBinomialCoefficient(k, initialCoefficient, i);
			initialCoefficient = result;
			double negativeBinomialProb = initialCoefficient * std::pow(p, k) * std::pow(1 - p, i);
			// TO CHECK: in the binomial function I had issues with std::pow not working when k is large or p is very small. Should I change this here also?
			sum += negativeBinomialProb;
			//std::cout << i << " = " << negativeBinomialProb << std::endl;
			pmf.push_back(negativeBinomialProb);
			//std::cout << "Prob that k = 0, nbinom coefficient = " << initialCoefficient << " " << std::pow(p, k) << " " << std::pow(1 - p, i) << std::endl;
			i++;

			if (std::abs(sum - prevSum) < epsilon) {

				unchangedSteps++;
				if (unchangedSteps >= maxUnchangedSteps)
				{
					std::cout << "Break due to unchanged sum of probabilities.\n";
					break;
				}
			}
			else {
				unchangedSteps = 0;
			}

			prevSum = sum;
		}

		//std::cout << "Total PMF sum = " << sum << std::endl;

		return pmf;
	}

	std::vector<double> DiscreteDist::GetGeometricAdanPMF(double p)
	{
		std::vector<double> pmf;

		double sum = 0.0;
		double epsilon = 1e-8;
		size_t i = 0;
		while (sum < 1.0 - epsilon) {
			double geometricProb = (1 - p) * std::pow(p, i);
			sum += geometricProb;
			pmf.push_back(geometricProb);
			i++;
		}
		return pmf;
	}

	std::vector<double> DiscreteDist::GetMixPMF(std::vector<double> pmf1, std::vector<double> pmf2, double p1, double p2)
	{
		// Determine maximum length of the two pmfs
		size_t maxLength = std::max(pmf1.size(), pmf2.size());
		//std::cout << "Getting mixed PMF of size " << maxLength << "\n";
		// Extend the shorter pmf with zeros
		std::vector<double> extended_pmf1 = pmf1;
		extended_pmf1.resize(maxLength, 0.0);

		std::vector<double> extended_pmf2 = pmf2;
		extended_pmf2.resize(maxLength, 0.0);

		// Combine the pmfs based on the given weight (q)
		std::vector<double> combined_pmf(maxLength);
		for (size_t i = 0; i < maxLength; ++i)
		{
			combined_pmf[i] = p1 * extended_pmf1[i] + p2 * extended_pmf2[i];
		}

		return combined_pmf;
	}

	std::vector<double> DiscreteDist::GetBinomialCoefficientVector(size_t n) {
		size_t iterator = 0;
		double coefficient = 1.0;
		std::vector<double> coefficientVector;
		for (size_t iterator = 0; iterator <= n; ++iterator) {
			if (iterator > 0) {
				coefficient *= (n - iterator + 1);
				coefficient /= iterator;
			}
			if (std::isinf(coefficient)) {
				coefficient = 0.0;
			}
			coefficientVector.push_back(coefficient);
			//std::cout << coefficient << std::endl;
		}
		return coefficientVector;
	}

	double DiscreteDist::GetNegativeBinomialCoefficient(size_t n, double last_coefficient, size_t last_iterator) {
		double coefficient = last_coefficient;
		if (last_iterator > 0) {
			coefficient *= (n + last_iterator - 1);
			coefficient /= (last_iterator);
		}
		//std::cout << "Coefficient: " << coefficient;
		return coefficient;
	}

	DiscreteDist DiscreteDist::GetAdanDist(double mean, double stdev)
	{
		// mixture distributions so initialize them properly
		std::vector<double> pmf1, pmf2;
		std::vector<double> adan_pmf;

		// Check if it is even a feasible distribution, satisfying Adan's demand condition
		if (DiscreteDist::CheckAdanDemandCondition(mean, stdev))
		{
			double a = (stdev / mean) * (stdev / mean) - 1 / mean;
			size_t k;

			if (std::abs(a) < 1e-3) // Poisson distribution
			{
				//std::cout << "will start calculating for Poisson distribution, a = " << a << '\n';
				adan_pmf = DiscreteDist::GetPoissonAdanPMF(mean);
			}
			else if (a < 0) // Binomial mixture distribution
			{
				//std::cout << "will start calculating for binomial mixture distribution, a = " << a << '\n';
				if (std::abs(a + 1) < 1e-10)
				{
					a = -1 + 1e-10;
				}
				k = 1;
				while (!(-1.0 / k <= a && a <= -1.0 / (k + 1)))
				{
					k += 1;
				}
				double q = (1.0 + a * (1.0 + k) + std::sqrt(-a * k * (1.0 + k) - k)) / (1.0 + a);
				double p = mean / (k + 1.0 - q);
				//std::cout << "calculated values for binomial mix: k = " << k << ", p = " << p << ", q = " << q << '\n';
				pmf1 = DiscreteDist::GetBinomialAdanPMF(k, p);
				pmf2 = DiscreteDist::GetBinomialAdanPMF((k + 1), p);
				adan_pmf = DiscreteDist::GetMixPMF(pmf1, pmf2, q, (1 - q));
			}
			else if (0 < a && a < 1) // Negative binomial mixture
			{
				//std::cout << "will start calculating for negative binomial mixture distribution, a = " << a << '\n';
				k = 1;
				while (!(1.0 / (k + 1) <= a && a <= 1.0 / k))
				{
					k += 1;
				}
				double q = ((1.0 + k) * a - std::sqrt((1.0 + k) * (1.0 - a * k))) / (1.0 + a);
				double p = mean / (k + 1.0 - q + mean);
				//std::cout << "calculated values for negative binomial mix: k = " << k << ", p = " << p << ", q = " << q << '\n';
				//std::cout << "Getting PMF 1 \n";
				pmf1 = DiscreteDist::GetNegativeBinomialAdanPMF(k, 1 - p);
				//std::cout << "Getting PMF 2 \n";
				pmf2 = DiscreteDist::GetNegativeBinomialAdanPMF((k + 1), 1 - p);
				adan_pmf = DiscreteDist::GetMixPMF(pmf1, pmf2, q, (1 - q));
			}
			else if (a >= 1) // Geometric mixture
			{
				//std::cout << "will start calculating for geometric mixture distribution, a = " << a << '\n';
				double var_positive = 1.0 + a + std::sqrt(a * a - 1.0);
				double var_negative = 1.0 + a - std::sqrt(a * a - 1.0);
				double p1 = (mean * var_positive) / (2.0 + mean * var_positive);
				double q1 = 1.0 / var_positive;
				double p2 = (mean * var_negative) / (2.0 + mean * var_negative);
				double q2 = 1.0 / var_negative;
				//std::cout << "calculated values for geometric mix: p1 = " << p1 << ", p2 = " << p2 << ", q1 = " << q1 << ", q2 = " << q2 << '\n';
				pmf1 = DiscreteDist::GetGeometricAdanPMF(p1);
				pmf2 = DiscreteDist::GetGeometricAdanPMF(p2);
				adan_pmf = DiscreteDist::GetMixPMF(pmf1, pmf2, q1, q2);
			}
			else
			{
				std::cout << "Distribution not ready yet";
			}
		}
		else
		{
			std::cout << "No feasible non-negative integer distribution";
		}
		/*for (int i = 0; i < adan_pmf.size(); i++) {
			std::cout << "i - " << std::to_string(adan_pmf[i]) << std::endl;
		}*/
		return DiscreteDist(adan_pmf, 0);
	}
	DiscreteDist DiscreteDist::GetZeroDist()
	{
		return GetConstantDist(0);
	}

	bool DiscreteDist::CheckAdanDemandCondition(double mean, double stdev)
	{
		// Checking lemma 2.1 (necessary condition for non-negative discrete distribution)
		// Adan, Eenige & Resing (1995)
		const double epsilon = 1e-6; // Tolerance level
		bool nearInteger = std::abs(mean - std::round(mean)) < epsilon;
		bool nearZeroSigma = std::abs(stdev) < epsilon;
		bool nearZeroMean = std::abs(mean) < epsilon;

		if (nearZeroMean)
		{
			// Handle the case when mean is close to zero
			// You can choose to consider it as a valid condition or return false
			// Here, we choose to return false
			return true;
		}

		double covSquared = (stdev / mean) * (stdev / mean);
		size_t k = static_cast<size_t>(std::floor(mean));
		bool validCondition = false;

		if (covSquared >= ((2 * k + 1) / mean) - (k * (k + 1) / (mean * mean)) - 1)
		{
			validCondition = true;
		}
		else if (nearInteger && nearZeroSigma)
		{
			validCondition = true;
		}

		if (!validCondition)
		{
			//std::cout << "covSquared" << covSquared << " !>= " << ((2 * k + 1) / mean) - (k * (k + 1) / (mean * mean)) - 1 << std::endl;
		}
		return validCondition;
	}

	DiscreteDist DiscreteDist::GetCustomDist(const std::vector<double>& pmf, int64_t offset)
	{
		if (!IsProbMassFunction(pmf))
		{
			throw DynaPlex::Error("Input vector is not a probability mass function, custom.");
		}
		return DiscreteDist(pmf, offset);
	}

	DiscreteDist DiscreteDist::GetCustomDist(std::vector<double>&& pmf, int64_t offset)
	{
		if (!IsProbMassFunction(pmf))
		{
			throw DynaPlex::Error("Input vector is not a probability mass function, custom");
		}
		return DiscreteDist(std::move(pmf), offset);
	}

	DiscreteDist DiscreteDist::GetPoissonDist(double mean)
	{
		if (mean < 0.0)
		{
			throw DynaPlex::Error("DiscreteDist: mean must be non-negative.");
		}
		std::vector<double> probVec;

		int64_t uBound = (int64_t)(mean + 7.0 + 7.0 * std::sqrt(mean));
		if (mean < 100.0)
		{
			probVec.reserve(uBound);
			int64_t i = 0;
			double factor = std::exp(-mean);
			while (i < uBound)
			{
				probVec.push_back(factor);
				factor *= mean / (++i);
			}
		}
		else
		{//use normal approximation:
			int64_t i = 0;
			while (i < uBound)
			{
				double next = 1.0 / std::sqrt(2 * PI * mean) *
					std::exp(-(i - mean) * (i - mean) / (2 * mean));
				probVec.push_back(next);
				i++;
			}
		}
		int64_t min = 0;
		Trim(probVec, min);
		return DiscreteDist(std::move(probVec), min);

	}

	DiscreteDist DiscreteDist::GetGeometricDist(double mean)
	{
		if (mean < 0.0)
		{
			throw DynaPlex::Error("DiscreteDist: mean must be non-negative.");
		}
		std::vector<double> probVec;
		double p = 1.0 / (1.0 + mean);
		double prob = p;
		while (prob > epsilon)
		{
			probVec.push_back(prob);
			prob *= (1 - p);
		}
		if (!IsProbMassFunction(probVec))
		{
			throw DynaPlex::Error("Input vector is not a probability mass function, geometric.");
		}
		return DiscreteDist(std::move(probVec), 0);

	}

	double DiscreteDist::ProbabilityAt(int64_t value) const 
	{
		if (value < min || value > Max())
		{
			return 0.0;
		}
		return translatedPMF[value - min];
	}

	double DiscreteDist::Expectation() const {
		double expectation = 0.0;
		for (const auto& [qty,prob] : *this) {
			expectation += qty * prob;
			//std::cout << std::to_string(qty) << "-" << std::to_string(prob) << std::endl;
		}
		return expectation;
	}

	double DiscreteDist::Variance() const {
		double expectation = Expectation();
		double variance = 0.0;
		for (const auto& [qty, prob] : *this) {
			variance += prob * (qty - expectation) * (qty - expectation);
		}
		return variance;
	}

	double DiscreteDist::Entropy() const {
		double entropy = 0.0;
		for (const auto& [qty, prob] : *this) {
			if (prob > 0.0)
				entropy -= prob * std::log(prob);
		}
		return entropy;
	}

	

	double DiscreteDist::StandardDeviation() const {
		return std::sqrt(Variance());
	}



	int64_t DiscreteDist::GetSample(DynaPlex::RNG& rng) const {
		// Generate a uniform random number between 0 and 1
		double randomValue = rng.genUniform();
		double cumulativeProbability = 0.0;
		for (size_t i = 0; i < translatedPMF.size(); i++) {
			cumulativeProbability += translatedPMF[i];
			if (randomValue < cumulativeProbability) {
				return min + static_cast<int64_t>(i);
			}
		}

		// This should technically never be reached if probabilities sum to 1, 
		// but it handles potential numerical inaccuracies.
		return Max();
	}
	

}