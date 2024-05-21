import torch
import os
import json
import sys
import tianshou as ts
import numpy as np

from torch.utils.tensorboard import SummaryWriter
from tianshou.utils import TensorboardLogger

from torch.optim.lr_scheduler import ExponentialLR

from dp import dynaplex
from dp.utils.tianshou.network_wrapper import TianshouModuleWrapper
from dp.gym.base_env import BaseEnv
from scripts.networks.lot_sizing_actor_critic_mlp import CriticMLP, ActorMLP


#set to false to test existing ppo checkpoint
train = False

# give the environment variables to initiate mdp
vars = {
    "id":                       "lot_sizing",
    "penaltyCost":              9.0,
    "holdingCost":              1.0,
    "setupCost":                200.0,
    "setupTime":                0,
    "capacity":                 22,
    "nrProducts":               5,
    "initial_mean":             4.0,
    "initial_deviation":        1.0,
    "smoothingParameter":       0.0,
    "backorderThresholdAMBS":	0.0,
    "inventoryThresholdAMBS":	1.0,
    "setupThresholdAMBS":		1,
    "isNonStationary":			False,
    "isAMBS": 					False,
}

mdp = dynaplex.get_mdp(**vars)

# Training parameters
train_args = {"hidden_dim": 128,
              "lr": 6e-4,
              "batch_size": 64,
              "nr_train_envs": 8,
              "nr_test_envs": 8,
              "max_epoch": 50,
              "episode_per_collect": 100,
              "step_per_epoch": 2048,
              "repeat_per_collect": 10,
              "replay_buffer_size": 20000,
              "episode_per_test": 25,
              }


def policy_path():
    path = os.path.normpath(dynaplex.filepath(mdp.identifier(), "ppo_policy_scaled"))
    return path


def save_best_fn(policy):
    save_path = policy_path()
    dynaplex.save_policy(policy.actor.wrapped_module,
                   {'input_type': 'dict', 'num_inputs': mdp.num_flat_features(), 'num_outputs': mdp.num_valid_actions()},
                   save_path)

def get_env():
    return BaseEnv(mdp, num_periods_until_done=100)

def get_test_env():    
    return BaseEnv(mdp, num_periods_until_done=100)

def preprocess_function(**kwargs):
    """
    Observations contain the mask as part of a dictionary.
    This function ensures that the data gathered in training and testing are in the correct format.
    """
    if "obs" in kwargs:
        obs_with_tensors = [
            {"obs": torch.from_numpy(obs['obs']).to(torch.float).to(device=device),
             "mask": torch.from_numpy(obs['mask']).to(torch.bool).to(device=device)}
            for obs in kwargs["obs"]]
        kwargs["obs"] = obs_with_tensors
    if "obs_next" in kwargs:
        obs_with_tensors = [
            {"obs": torch.from_numpy(obs['obs']).to(torch.float).to(device=device),
             "mask": torch.from_numpy(obs['mask']).to(torch.bool).to(device=device)}
            for obs in kwargs["obs_next"]]
        kwargs["obs_next"] = obs_with_tensors
    #if "rew" in kwargs:
    #    scale_factor = 2000
    #    kwargs["rew"] = [max(rew/ scale_factor, -10)  for rew in kwargs["rew"]]
    return kwargs

'''
def preprocess_function(**kwargs):
    """
    Observations contain the mask as part of a dictionary.
    This function ensures that the data gathered in training and testing are in the correct format.
    Additionally, it scales rewards by dividing by same factor as paper 1.
    """
    state_scale_list = []
    for i in range(0, vars['nrProducts'] + 1):
        state_scale_list.append(vars['initial_mean']) #demand
        state_scale_list.append(vars['initial_deviation']) # deviation
        state_scale_list.append(15*vars['initial_mean']) # inventory
        state_scale_list.append(vars['capacity']) # production quantity
        state_scale_list.append(1.0) # setup
    state_scale_list.append(vars['capacity'])
    state_scale_vector = np.array(state_scale_list)
    if "obs" in kwargs:
        obs_with_tensors = [
            {"obs": (torch.from_numpy(obs['obs']).to(torch.float)/torch.tensor(state_scale_vector).to(torch.float)).to(device=device),
             "mask": torch.from_numpy(obs['mask']).to(torch.bool).to(device=device)}
            for obs in kwargs["obs"]]
        kwargs["obs"] = obs_with_tensors
    if "obs_next" in kwargs:
        obs_with_tensors = [
            {"obs": (torch.from_numpy(obs['obs']).to(torch.float)/torch.tensor(state_scale_vector).to(torch.float)).to(device=device),
             "mask": torch.from_numpy(obs['mask']).to(torch.bool).to(device=device)}
            for obs in kwargs["obs_next"]]
        kwargs["obs_next"] = obs_with_tensors
    if "rew" in kwargs:
        scale_factor = 2000
        kwargs["rew"] = [max(rew/ scale_factor, -10)  for rew in kwargs["rew"]]
    return kwargs
'''
if __name__ == '__main__':

    if train:
        model_name = "ppo_model_dict_scaled.pt"     #used for tensorboard logging
        device = "cuda" if torch.cuda.is_available() else "cpu"

        # define actor network structure
        actor_net = ActorMLP(
            input_dim=mdp.num_flat_features(),
            hidden_dim=train_args["hidden_dim"],
            output_dim=mdp.num_valid_actions(),
            min_val=torch.finfo(torch.float).min
        ).to(device)

        # define critic network structure
        critic_net = CriticMLP(
            input_dim=mdp.num_flat_features(),
            hidden_dim=train_args["hidden_dim"],
            output_dim=mdp.num_valid_actions(),
            min_val=torch.finfo(torch.float).min
        ).to(device).share_memory()

        # define optimizer
        optim = torch.optim.Adam(
            params=list(actor_net.parameters()) + list(critic_net.parameters()),
            lr=train_args["lr"]
        )

        # define PPO policy
        policy = ts.policy.PPOPolicy(TianshouModuleWrapper(actor_net), critic_net, optim,
                                     dist_fn=torch.distributions.categorical.Categorical,
                                     deterministic_eval=True, advantage_normalization=True,
                                     reward_normalization=False, discount_factor=1,
                                     )
        policy.action_type = "discrete"

        # a tensorboard logger is available to monitor training results.
        # log in the directory where all mdp results are stored:
        log_path = dynaplex.filepath(mdp.identifier(), "tensorboard_logs", model_name)
        writer = SummaryWriter(log_path)
        logger = TensorboardLogger(writer)

        # create nr_envs train environments
        train_envs = ts.env.DummyVectorEnv(
            [get_env for _ in range(train_args["nr_train_envs"])]
        )
        if train:
            collector = ts.data.Collector(policy, train_envs, ts.data.VectorReplayBuffer(train_args["replay_buffer_size"], train_args["nr_train_envs"]), exploration_noise=False, preprocess_fn=preprocess_function)
            collector.reset()

        # create nr_envs test environments
        test_envs = ts.env.DummyVectorEnv(
            [get_test_env for _ in range(train_args["nr_test_envs"])]
        )
        if train:
            test_collector = ts.data.Collector(policy, test_envs, exploration_noise=False, preprocess_fn=preprocess_function)
            test_collector.reset()

        if train:
            # train the policy
            print("Starting training")
            policy.train()
            np.random.seed(1)
            trainer = ts.trainer.OnpolicyTrainer(
                policy, 
                collector, 
                test_collector=test_collector,
                episode_per_test=train_args['episode_per_test'],
                max_epoch=train_args["max_epoch"],
                step_per_epoch=train_args["step_per_epoch"],
                episode_per_collect=train_args["episode_per_collect"],
                batch_size=train_args["batch_size"],
                repeat_per_collect=train_args["repeat_per_collect"],
                logger=logger, test_in_train=True,
                show_progress=True,
                save_best_fn=save_best_fn)
            print(f'save location:{policy_path()}')
            result = trainer.run()
            print(f'Finished training!')

    policies = [mdp.get_policy(id="rollout", backorder_threshold = 0.0, inventory_threshold = 1.0, setup_threshold = 1), dynaplex.load_policy(mdp, policy_path())]
    comparer = dynaplex.get_comparer(mdp, number_of_trajectories=10000, periods_per_trajectory=100, rng_seed=12)

    comparison = comparer.compare(policies)
    result = [(item['policy']['id'], item['mean']) for item in comparison]
    print(result)
