# License and third-party attribution status

## Project license

**MIT License** (see [LICENSE](../LICENSE)), copyright 2026 Joseph Alan B. Vergara. Third-party packages and vendor documentation remain under their own terms as described below.

## Third-party software

The project uses third-party packages and toolchains listed in `frontend/package-lock.json`, `platformio.ini`, and the PlatformIO environment. The firmware build obtains STM32CubeF4 and the FreeRTOS kernel/ARM_CM4F port from the pinned PlatformIO packages; those upstream sources are not original ParcelSense code. React, React DOM, Vite, TypeScript, and their transitive packages are third-party software bundled into the frontend build.

This file is an attribution placeholder, not a complete third-party license inventory. Before redistributing source or built artifacts, generate and review a license/SBOM inventory for the exact lockfiles and PlatformIO package revisions, include required upstream notices, and retain each vendor's terms. Do not copy vendor source into this repository without recording its origin and license.

## Hardware documentation

The official RT-Thread Spark-1 schematic `SCH_Spark-1_V1_0.pdf` (Rev HW1.1) is referenced for the service-module pin map. It remains vendor documentation and is not redistributed in this repository.

## Project-owned material

Authorship and ownership of project source, documentation, generated evidence, and any instructor-provided materials must be confirmed by the project team. This document does not claim ownership of third-party code, brand marks, course materials, or hardware documentation.
