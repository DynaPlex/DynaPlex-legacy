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

		public:
			bool period_planned = false;
			AMBSPolicy(std::shared_ptr<const MDP> mdp);
			int64_t GetAction(const MDP::State& state);
		};

	}
}

