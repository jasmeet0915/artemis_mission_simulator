# lunar_illuminator

A ROS 2 node that drives the simulator's sun light from the Sun direction published by [`lunar_sky_tracker`](../lunar_sky_tracker/).

<p align="center">
  <img src="media/shackleton_lroc_vs_sim.gif" alt="Shackleton crater in November 2011: real LROC images next to the Gazebo simulation"/>
  <br/>
  <em>Shackleton crater through November 2011: real LROC WAC images (left) and Gazebo lit by <code>lunar_sky_tracker</code> + <code>lunar_illuminator</code> at the same times (right). Sun <code>intensity</code> raised to 20 to match the LROC exposure. LROC images: NASA/GSFC/Arizona State University.</em>
</p>

## Overview

`lunar_illuminator` turns the sky tracker's Sun into the light that actually shades the terrain. It is split in two so that the ROS side does not depend on any simulator:

- **`IlluminatorNode`** (simulator-agnostic) subscribes to the mission manager's latched site metadata and to the sky tracker's Sun, and stores the latest of each. It knows nothing about how a simulator lights its scene.
- **A `SimulatorIlluminator`** holds that latest mission site and Sun, and a derived class applies them to its simulator from its own update loop. ROS message arrival never drives the simulator directly. **`GazeboIlluminator`** is the Gazebo implementation.

Every simulator-specific convention (how a site maps to a world, which way the light vector points, how the terrain is placed) lives in the simulator implementation, not in the node.

## Usage

The node is part of the mission stack, so `artemis liftoff` already runs it in the `sky_tracker` tmux window, in a pane below the tracker. To run it on its own:

```bash
ros2 launch lunar_illuminator lunar_illuminator.launch.py use_sim_time:=true
```

No site argument: the illuminator learns the site from `/mission/site_metadata` and starts lighting the world once that arrives.

```bash
gz topic -e -t /world/shackleton_rim_world/light_config
```

### Topics

| Topic | Type | Direction |
|-------|------|-----------|
| `/mission/site_metadata` | `artemis_mission_interfaces/SiteMetadata` | Subscribed (latched): names the site, and so the Gazebo world |
| `/lunar_sky_tracker/sun` | `artemis_mission_interfaces/SkyObject` | Subscribed: the Sun's ENU direction over the site |
| `/world/<site>_world/light_config` | `gz.msgs.Light` (gz-transport) | Published by `GazeboIlluminator`: the full sun light, pointing away from the Sun |

### Parameters

| Parameter | Default | Description |
|-----------|---------|-------------|
| `site_metadata_topic` | `/mission/site_metadata` | Where the site metadata arrives |
| `sun_topic` | `/lunar_sky_tracker/sun` | Where the sky tracker's Sun arrives |
| `update_rate_hz` | `10.0` | How often `GazeboIlluminator` republishes the latest Sun to the world. Must be > 0 |
| `light_name` | `sun` | Must match the `<light>` name in the world SDF |
| `intensity` | `1.0` | Sun brightness. Keep it set: `gz.msgs.Light` sends 0 when unset, which switches the replaced sun off |
| `diffuse` | `[0.8, 0.8, 0.8, 1.0]` | RGBA; alpha defaults to 1 if only RGB is given |
| `specular` | `[0.2, 0.2, 0.2, 1.0]` | RGBA; alpha defaults to 1 if only RGB is given |
| `attenuation_range` | `1000.0` | Light range |
| `attenuation_constant` | `0.9` | Constant attenuation |
| `attenuation_linear` | `0.01` | Linear attenuation |
| `attenuation_quadratic` | `0.001` | Quadratic attenuation |
| `cast_shadows` | `true` | Whether the sun casts shadows |

The appearance defaults mirror `<light name="sun">` in the world SDFs, so the scene does not visibly change the moment the node takes over the light.

## How It Works

1. **Site:** `IlluminatorNode` receives the latched site metadata (a late-starting illuminator still gets it), rejects an empty `site_id`, and stores the site. A new site clears the stored Sun, which was computed for the old one.

2. **Sun:** Sun messages that arrive before any site are dropped. After that, the latest Sun is stored, including below-horizon ones: what night looks like is the scene's business.

3. **Gazebo loop:** `GazeboIlluminator` runs its own thread at `update_rate_hz`. Each pass it:
   - advertises `/world/<site>_world/light_config` when the site has changed (retrying on the next pass if that fails);
   - publishes the complete `gz.msgs.Light` with its direction set to the Sun vector, turned from ENU into the terrain's axes and negated (`gz.msgs.Light` wants the direction the light travels, from the Sun into the scene).

   The full light is sent every time, because Gazebo replaces the light rather than merging the change. An unchanged light is republished on purpose: it restores the light after a dropped message or a Gazebo restart.

`GazeboIlluminator` is given only the node's parameters and logging interfaces, so it cannot create ROS entities of its own.

### Terrain axes

Gazebo's heightmap visual ignores its pose rotation ([#29](https://github.com/jasmeet0915/artemis_mission_simulator/issues/29)), so the site terrain cannot be turned to line up with East/North. It stays in its DEM's polar stereographic grid axes, and `GazeboIlluminator` turns the Sun instead: a rotation about Up by the site longitude (`enuToTerrainGrid`). The sky tracker and `IlluminatorNode` stay in ENU and know nothing about this.

### Adding a simulator

Derive from `SimulatorIlluminator`, read `missionSite()` and `simSun()` from your simulator's own loop, and pass a factory to `IlluminatorNode` (see `src/gazebo/gz_illuminator_main.cpp`). The factory receives the node's parameters and logging interfaces.

### Package Structure

```
lunar_illuminator/
├── include/lunar_illuminator/
│   ├── illuminator_node.hpp         # IlluminatorNode: subscriptions, ordering, stores state
│   ├── simulator_illuminator.hpp    # SimulatorIlluminator: latest mission site and Sun
│   └── gazebo/
│       ├── gazebo_illuminator.hpp   # GazeboIlluminator: light parameters, illumination thread
│       └── gz_light.hpp             # Gazebo conventions: world name, light topic, terrain axes, light direction
├── src/
│   ├── illuminator_node.cpp
│   ├── simulator_illuminator.cpp
│   └── gazebo/
│       ├── gazebo_illuminator.cpp
│       ├── gz_light.cpp
│       └── gz_illuminator_main.cpp  # Wires IlluminatorNode to GazeboIlluminator
├── launch/lunar_illuminator.launch.py
├── config/lunar_illuminator_config.yaml
└── test/                            # gtests: base state, node (live rclcpp), Gazebo (gz-transport), helpers
```

The `illuminator_node` library links nothing from any simulator; only `gz_illuminator` links gz-transport and gz-msgs.

## Known Limitations

- **Gazebo world axes are not East/North.** They are the DEM grid axes, offset from ENU by the site longitude (see [Terrain axes](#terrain-axes)). Anything else that works in ENU inside Gazebo, such as a rover heading, needs the same offset.
- **No terrain horizon masking.** The Sun direction is the ideal-horizon geometry from the sky tracker; distant terrain blocking a low Sun is not modelled.
