import torch
import os
import json
import sys
import tianshou as ts

from torch.utils.tensorboard import SummaryWriter
from tianshou.utils import TensorboardLogger

from torch.optim.lr_scheduler import ExponentialLR

from dp import dynaplex
from dp.utils.tianshou.network_wrapper import TianshouModuleWrapper
from dp.gym.base_env import BaseEnv
from scripts.networks.lost_sales_actor_critic_mlp import CriticMLP, ActorMLP

# give the environment variables to initiate mdp
vars = {
    "id":                       "lot_sizing",
    "penaltyCost":              9.0,
    "holdingCost":              1.0,
    "setupCost":                200.0,
    "setupTime":                0,
    "capacity":                 22,
    "nrProducts":               5,
    "discount_factor":          1.0,
    "initial_mean":             4.0,
    "initial_deviation":        1.0,
    "smoothingParameter":       0.0,
    "backorderThresholdAMBS":	0.0,
    "inventoryThresholdAMBS":	0.8,
    "setupThresholdAMBS":		2
}

mdp = dynaplex.get_mdp(**vars)
print("features: ", mdp.num_flat_features(), ", actions: ", mdp.num_valid_actions())

# define PPO policy
policy = ts.policy.RandomPolicy()

env = BaseEnv(mdp)
obs = env.reset()
maxsteps = 10000
for i in range(0, maxsteps):
    

#print(initial_state)
res = env.step(1)
print(res)
res = env.step(9)
print(res)

policies = [mdp.get_policy("random"), mdp.get_policy("random")]
comparer = dynaplex.get_comparer(mdp, number_of_trajectories=256, periods_per_trajectory=10000, rng_seed=12)
comparison = comparer.compare(policies)
result = [(item['policy']['id'], item['mean']) for item in comparison]
print(result)
'''
print(initial_state.mask)
replay_buffer = ts.data.ReplayBuffer(size=10000)

# here we set up a collector with a single environment
collector = ts.data.Collector(policy, env, buffer=replay_buffer)

collector.collect(n_episode = 1, render = 0.03)
if __name__ == '__main__':
    print("inside the main loop")
'''