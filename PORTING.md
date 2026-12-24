# Porting Video OS to another camera

Ports and testing help are welcome. Video OS is licensed under GPL-2.0, so you can fork it and adapt it for a camera you own without asking permission first.

Video OS is built on Magic Lantern. A camera needs working Magic Lantern support before a Video OS port is practical. If Magic Lantern does not boot on your camera yet, the [Magic Lantern project](https://magiclantern.fm/) is the place to start.

## Before you start

- Confirm your exact camera model and installed Canon firmware version.
- Check whether Magic Lantern already supports that camera and firmware. Search the [Magic Lantern forum](https://www.magiclantern.fm/forum/) and ask if you are unsure.
- Open a [camera port proposal](https://github.com/muen-labs/magiclantern-video-os-firmware/issues/new?template=port-a-camera.yml) so work is not duplicated and other testers can help.
- Back up your card and files. Modifying camera firmware carries risk, including the risk of making the camera unusable. Do not install untested builds on a camera you depend on.

## Practical steps

1. Get a build environment working and build the current supported targets first. [CONTRIBUTING.md](CONTRIBUTING.md) covers the build environment and project conventions; the [developer guide](developer_guide/) covers the camera platform, hardware, and debugging.
2. Confirm an unmodified Magic Lantern build boots and can be recovered on your camera.
3. Use the existing Video OS platform folders (`platform/700D.115`, `platform/70D.112`, `platform/6D.116`, and `platform/EOSM.202`) as references for how the camera platform is set up.
4. Build the `modules/lvgl_ui` module and the platform target. See the build commands in the [README](README.md).
5. Port in small steps. Start with boot and LiveView, then get the LVGL interface, top HUD, and quick landing working. Buttons, touch, screen geometry, and sensor readout can differ by camera, so check each feature on the physical camera.
6. Document the camera model, firmware version, tested features, and known limitations. Be clear about anything that is untested or experimental.

## Licence and naming

- Video OS firmware contributions must stay under **GPL-2.0**. Keep the licence and existing attribution, and make the corresponding source available when you distribute a build. See [COPYING](COPYING) and [CONTRIBUTING.md](CONTRIBUTING.md).
- You may call a fork or port **Video OS**, including names such as **Video OS for EOS [camera model]**. You do not need separate permission to use the project name. If you use it, make it clear that your build is an unofficial community build and not an official release of this project. See [NAMING.md](NAMING.md). The design and content of the Video OS website are separate and are not licensed for reuse.
- When sharing a build, link back to this repository and state what changed. A short build/test log helps other people trust and reproduce it.

Questions and build notes are welcome in the [issues](https://github.com/muen-labs/magiclantern-video-os-firmware/issues).
