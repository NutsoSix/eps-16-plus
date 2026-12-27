# Third-party notices
EPS-16 PLUS as a whole is licensed under the GNU AGPLv3 (`LICENSE.txt`).

- **JUCE 9.0.1** (used under its AGPLv3 option): https://juce.com. It includes the Steinberg VST3 SDK (MIT) and the ASIO
  interface headers (used under GPLv3, standalone app only).
- **MAME** `es5510.cpp` and `es5506.cpp` (BSD-3-Clause), copyright Christian Brunschen and Aaron Giles: the signal processor core and the filter equations follow them.
- **Disk image readers** (`Source/disk`): from SECTOR-9 (NutsoSix, AGPLv3), https://github.com/NutsoSix/sector9.
  They contain the E-mu envelope time and pan tables of **emu3bm** by David García Goñi (GPLv3). Formats were worked out with
  the documentation of emu3fs, emu3bm, mpc2emu and EnsoniqFS (GPL).
- **Chakra Petch** and **VT323** fonts (SIL OFL 1.1): see `licenses`.
- **ASIO** and **VST** are trademarks of Steinberg Media Technologies GmbH.
- Ensoniq and EPS are trademarks of their owners, named here only to say what is emulated.

BSD-3-Clause text for the MAME parts:

Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:
1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.
2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.
3. Neither the name of the copyright holder nor the names of its contributors may be used to endorse or promote products derived from this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
