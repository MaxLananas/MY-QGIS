"""Validate a relocated Windows bundle without any runner dependency paths."""

import os
import tempfile
from pathlib import Path

from osgeo import gdal
from qgis._3d import Qgs3D
from qgis.core import (
    Qgis,
    QgsApplication,
    QgsCoordinateReferenceSystem,
    QgsProviderRegistry,
    QgsVectorLayer,
)
from qgis.gui import QgsMapCanvas

root = Path(__file__).resolve().parent
QgsApplication.setPrefixPath(str(root), True)
with tempfile.TemporaryDirectory(prefix="qgis-portable-smoke-") as profile:
    app = QgsApplication([], False, profile)
    app.initQgis()
    Qgs3D.initialize()
    providers = QgsProviderRegistry.instance().providerList()
    for provider in ("gdal", "ogr", "memory"):
        if provider not in providers:
            raise RuntimeError(f"Missing provider: {provider}: {providers}")
    crs = QgsCoordinateReferenceSystem("EPSG:4326")
    if not crs.isValid():
        raise RuntimeError("EPSG:4326 unavailable (check PROJ database)")
    layer = QgsVectorLayer("Point?crs=EPSG:4326", "smoke", "memory")
    if not layer.isValid():
        raise RuntimeError("Cannot create a vector layer")
    canvas = QgsMapCanvas()
    canvas.setLayers([layer])
    canvas.resize(320, 240)
    app.processEvents()
    del canvas
    del layer
    print(f"QGIS {Qgis.QGIS_VERSION}; GDAL {gdal.VersionInfo()}; 3D bindings loaded")
    print(f"Prefix: {QgsApplication.prefixPath()}")
    print(f"Providers: {providers}")
    print(f"PROJ_DATA: {os.environ.get('PROJ_DATA')}")
    app.exitQgis()
print("PORTABLE_SMOKE_OK")
