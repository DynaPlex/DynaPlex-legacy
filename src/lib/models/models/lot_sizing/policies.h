#pragma once
#include <cstdint>
#include "mdp.h"
#include "dynaplex/vargroup.h"
#include <memory>

namespace DynaPlex::Models {
	namespace lot_sizing /*must be consistent everywhere for complete mdp defininition and associated policies.*/
	{
		class MDP;

		class AMBSPolicy
		{
			//this is the MDP defined inside the current namespace!
			std::shared_ptr<const MDP> mdp;
			const VarGroup varGroup;
			double backorder_threshold;
			double inventory_threshold;
			int64_t setup_threshold;

		public:
			bool period_planned = false;
			AMBSPolicy(std::shared_ptr<const MDP> mdp, const VarGroup& config);
			int64_t GetAction(const MDP::State& state);
			std::tuple<std::vector<int64_t>, int64_t> PlanProduction(const MDP::State& state);
			double CalculateExpectedBacklogCosts(int64_t inventory, std::vector<DiscreteDist::QtyProb> pmf) const;
			int64_t ArgMax(const std::vector<double> values);
		};

	}
}

