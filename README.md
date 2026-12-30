# YCCC SO2R Mini firmware

Replacement firmware for the Arduino Nano-based YCCC SO2R Mini (hardware developed by NN1C) and Mini Plus (hardware developed by DJ5CW). The Mini switches transmit and receive focus between two radios and includes a WinKey-compatible CW keyer. It works with the companion **SO2R Mini Bridge** for Windows, which presents separate OTRSP and WinKey interfaces to logging software.

## Getting started

- [Download the beta release](https://github.com/k1xm/SO2RMini/releases/tag/0.9-dev20).
- Companion repository: [SO2R Mini Bridge](https://github.com/k1xm/SO2RMiniBridge) ([beta download](https://github.com/k1xm/SO2RMiniBridge/releases/tag/0.3.36)).

- [SO2R Mini User Manual (PDF)](docs/SO2R-Mini-User-Manual-0.9.pdf) — hardware, station cables, Bridge installation, logger configuration, operation, paddle profiles and firmware updates.
- [Editable manual (Word)](docs/SO2R-Mini-User-Manual-0.9.docx).
- [Documentation index](docs/DOCUMENTATION_INDEX.md) — technical and developer references.

The original Mini firmware is not compatible with the Bridge. Follow Appendix A of the manual to install the replacement application HEX using AVRDUDESS. No Arduino development environment is required for the firmware installation procedure.

## Building and testing

See [Building the firmware](docs/BUILD.md). The source in this checkpoint is **0.9-dev20**, with original Mini selected by default. The original Mini has completed functional testing; Mini Plus builds successfully and physical beta qualification is separate. See [qualification results](docs/QUALIFICATION_DEV20.md).

## License

Firmware and host test software: [BSD 3-Clause](LICENSE), copyright © 2026 Paul Young, K1XM (retain existing notices). Original documentation: [CC BY 4.0](docs/LICENSE.md). Third-party materials retain their own terms.

Hardware references: [Original Mini](https://nn1c.org/so2r/) and [Mini Plus](https://fkurz.net/ham/so2rminiplus/).
