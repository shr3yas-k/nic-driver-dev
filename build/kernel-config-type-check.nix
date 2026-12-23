{
  pkgs,
  lib,
  ...
}:
{
  nixpkgs,
  structuredExtraConfig,
}:
rec {
  module = import "${nixpkgs}/nixos/modules/system/boot/kernel_config.nix";
  # used also in apache
  # { modules = [ { options = res.options; config = svc.config or svc; } ];
  #   check = false;
  # The result is a set of two attributes
  moduleStructuredConfig =
#nix module system for type checks. modules = [schemaModule userModule] is the format
    (lib.evalModules {
      modules = [
        module
        {
          settings = structuredExtraConfig;
          
          #this just sets a name for what to print in the stacktrace if type
          #error occurs in the above check.
          _file = "structuredExtraConfig";
        }
      ];
    }).config;

  structuredConfig = moduleStructuredConfig.settings;
}
