<!-- Actual Control modifications: 2027-01-01 by A. Ichou; see NOTICE.md. -->
# Building Deskflow

To build Deskflow you need at least:
    - Xcode with Swift 6
    - [cmake] 3.29+
    - [openssl] 3.0+
    - a network the first time: CMake downloads [sparkle]

By default a build of Deskflow will: 
     - The GUI application `deskflow`
     - The Core application `deskflow-core`
     - Tests that will be run as part of the build process

## Configuration

Deskflow supports the following CMake options:

|         Option           |            Description                  |   Default Value    | Additional requirements |
:-------------------------:|:---------------------------------------:|:------------------:|:-----------------------:|
| BUILD_TESTS              | Build unit tests and legacy tests       | ON                 | |
| BUILD_OSX_BUNDLE         | Build an app bundle (macOS only)        | ON                 | |
| ENABLE_COVERAGE          | Enable test coverage                    | OFF                | `gcov` |
| SKIP_BUILD_TESTS         | Skip running of tests at build time     | OFF                | |
| APPLE_CODESIGN_DEV       | Apple codesign cert ID for development  | Not set            | | 
| UPDATE_KEY               | Public key updates are signed with; without it the app has no updates | Not set | |
| UPDATE_FEED              | Address where the app looks for updates | Releases on GitHub | |

Example cmake configuration:
`cmake -S. -Bbuild -DCMAKE_INSTALL_PREFIX=<INSTALLPREFIX>`

### macOS codesign

The code signing option `APPLE_CODESIGN_DEV` is only for local development and not intended for distributed bundles. 

Signing for local development and signing for the distribution bundle must be different because of development entitlements which are unlikely to be safe for use in production. It is impractical (i.e. very slow and cumbersome) to use the distribution bundle for local development. When developing locally, the app bundle is partial and does not contain dependencies and uses external libs, e.g. installed with Homebrew; the entitlements allow those external libs to be loaded which is not allowed by default.

For development codesign:

1. Install Xcode
2. Go to Settings -> Accounts
3. Add your account (requires a free Apple Developer ID)
4. Manage certificates -> Add -> Apple Development
5. To get your ID, run: `security find-identity -v -p codesigning login.keychain-db`
6. Pass the ID to CMake, e.g. `-DAPPLE_CODESIGN_DEV=Apple Development: bob@exmaple.com (KLGSJHLFXY)`
7. Configure and build
8. To verify, run: `codesign -d -r- build/bin/Deskflow.app`

## Build

After configuring you should be able to run make to build all targets.

`cmake --build build`

## Install

 To test installation run `DESTDIR=<installDIR> cmake --install build` to install into `<installDir>/<CMAKE_INSTALL_PREFIX>`

 Running `cmake --install build` will install to the `CMAKE_INSTALL_PREFIX`

[cmake]:https://cmake.org/
[openssl]:https://www.openssl.org/
[sparkle]:https://sparkle-project.org/
