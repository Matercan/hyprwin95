{
  inputs.nixpkgs.follows = "hyprland/nixpkgs";
  inputs.hyprland.url = "github:hyprwm/hyprland";

  outputs =
    {
      self,
      nixpkgs,
      hyprland,
    }:
    let
      systems = [
        "x86_64-linux"
        "aarch64-linux"
      ];
      inherit (nixpkgs) lib;
      eachSystem = lib.genAttrs systems;
      pkgsForEach = nixpkgs.legacyPackages;
    in
    {
      packages = eachSystem (system: {
        default = pkgsForEach.${system}.callPackage ./nix/package.nix { };
      });

      devShells = eachSystem (
        system: with pkgsForEach.${system}; {
          default = mkShell.override { stdenv = gcc14Stdenv; } {
            name = "hyprwin95";
            buildInputs = [ hyprland.packages.${system}.hyprland ];
            inputsFrom = [ hyprland.packages.${system}.hyprland ];
          };
        }
      );
    };
}
