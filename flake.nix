{
  description = "My Version of the RTL8139 Driver";

  inputs = {
    nixpkgs.url = "github:nixos/nixpkgs/nixpkgs-unstable";
  };

  outputs =
    {
      self,
      nixpkgs,
    }:
    let
      system = "x86_64-linux";
      pkgs = nixpkgs.legacyPackages.${system};

      buildLib = pkgs.callPackage ./build { };

      linuxConfigs = pkgs.callPackage ./configs/kernel.nix {
        enableBPF = false;
        enableRust = false;
        enableKdf = false;
      };

      inherit (linuxConfigs) kernelArgs kernelConfig;

      kernelConfigTypeCheck = buildLib.buildKernelConfigTypeCheck {
        inherit (kernelConfig)
          structuredExtraConfig
          ;
        inherit nixpkgs;
      };

      configfile = buildLib.buildKernelConfig {
        inherit (kernelConfig)
          generateConfigFlags
          ;
        inherit kernelConfigTypeCheck kernel nixpkgs;
      };

      kernelDrv = buildLib.buildKernel {
        inherit (kernelArgs)
          src
          modDirVersion
          version
          kernelPatches
          ;

        inherit kernelConfigTypeCheck configfile nixpkgs;
      };

      #converts drv into a standard nixpkgs obj.
      linuxDev = pkgs.linuxPackagesFor kernelDrv;
      kernel = linuxDev.kernel;

      buildCModule = buildLib.buildCModule {
        inherit kernel;
      };

      myNetworkDriver = buildCModule {
        name = "my-network-driver";
        src = ./modules/driver;
      }; 

      initramfs = buildLib.buildInitramfs {
        inherit kernel;
        modules = [myNetworkDriver];

        extraBin = {
          strace = "${pkgs.strace}/bin/strace";
        };

        storePaths = [
          pkgs.foot.terminfo
        ];
      };

      runQemu = buildLib.buildQemuCmd { inherit kernel initramfs; };
      runGdb = buildLib.buildGdbCmd { inherit kernel; modules = [ myNetworkDriver ]; };

      devShell =
        let
          nativeBuildInputs =
            with pkgs;
            [
              bear
              git
              gdb
              qemu
              pahole
              just
            ];

          buildInputs = [ ];
        in
        pkgs.mkShell {
          inherit buildInputs nativeBuildInputs;
          #the following env variables are assigned to the respective derivation's string path.
          KERNEL = kernel.dev;
          KERNEL_VERSION = kernel.modDirVersion;
          KERNEL_IMG_DIR = kernel;
        };
    in
    {
      lib = {
        builders = import ./build/default.nix;
      };

      packages.${system} = {
        inherit
          initramfs
          kernelDrv
          kernel
          myNetworkDriver
          runGdb
          runQemu
          ;
        kernelConfig = configfile;
      };

      devShells.${system}.default = devShell;
    };
}
