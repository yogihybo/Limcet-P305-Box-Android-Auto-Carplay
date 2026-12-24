# Additional permission to the licence

This project's own code is licensed under the [GNU General Public License, version 3](LICENSE), with
the additional permission below. It exists because the Android Auto program needs this library to decode
video.

**`libmfc.so`.** Additional permission under GNU GPL version 3 section 7: if you modify this Program, or
any covered work, by linking or combining it with `libmfc.so`, the ArkMicro/Hantro video-decoder library
from the box's stock firmware (or a modified version of that library), the licensors of this Program
grant you additional permission to convey the resulting work. Corresponding Source for a non-source form
of such a combination need not include the source code for `libmfc.so`.

## What this doesn't cover

- **Other people's code.** This permission comes only from this project's copyright holders, for their own
  code. It doesn't change the terms of the `aasdk` message definitions or any other third-party part.
- **The library itself.** This gives you no rights to `libmfc.so`, which belongs to its owner.

If you change this project's code, you may remove this permission from your version.

OpenSSL needs no exception: the Android Auto program uses version 3.5, whose Apache 2.0 licence is
[compatible with GPL version 3](https://www.gnu.org/licenses/license-list.html#apache2). SSH and
`wpa_supplicant` use an older OpenSSL with a different licence, but they're separate programs with their own licences.
