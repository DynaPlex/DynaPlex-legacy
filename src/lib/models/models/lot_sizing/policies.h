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
			

		public:
			AMBSPolicy(std::shared_ptr<const MDP> mdp, const DynaPlex::VarGroup& config);
			int64_t GetAction(const MDP::State& state) const;
		};

		class AMBSLitePolicy
		{
			//this is the MDP defined inside the current namespace!
			std::shared_ptr<const MDP> mdp;
			const VarGroup varGroup;
			double backorder_threshold;
			double inventory_threshold;
			int64_t setup_threshold;


		public:
			AMBSLitePolicy(std::shared_ptr<const MDP> mdp, const DynaPlex::VarGroup& config);
			int64_t GetAction(const MDP::State& state) const;
		};

		class AMBSSuperLitePolicy
		{
			//this is the MDP defined inside the current namespace!
			std::shared_ptr<const MDP> mdp;
			const VarGroup varGroup;
			double mean_demand;
			double sigma_demand;
			double eoq_factor;
			int64_t setup_threshold;


		public:
			AMBSSuperLitePolicy(std::shared_ptr<const MDP> mdp, const DynaPlex::VarGroup& config);
			int64_t GetAction(const MDP::State& state) const;
		};


	}
}

