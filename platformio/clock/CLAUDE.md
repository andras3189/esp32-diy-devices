# Project description
This project is meant to be used on an EPS32-S3 microcontroller.
It's a DIY device but with quality in mind.

The device firmware should be stable.
The device will run continously, sometimes for months without a restart.
It is meant to be controlled with mqtt from home automation systems like Openhab.

The plan is to build devices for a few other people as well. They might will use the 
device independently, with mqtt disabled.
For example a clock, later with alarm functionality.

# Platformio environments
Each device has its own platformio environment.
This way it can be controlled at build time, what periferials which device has.

# General guidelines
Never run `pio` commands.
Be honest if my idea is not a good solution.
Don't compliment, but be clear if the solution is good or bad.

The project does not use hobby built arduino libraries if not needed. Some of them 
are usually very outdated, like not released since 2-3 years ago.

# External libraries
The `lib` folder actually contains symlinks to folders under `../modules`.
You don't have to ask permission to read the `../modules` folder.

# C++ coding
Avoid Strings because they can cause heap fragmentation.
Respect the formatting in `.clang-format` file.
Avoid heap usage because of possible memory fragmentation for long uptimes.
Keep lines shorter than 135 characters if possible.