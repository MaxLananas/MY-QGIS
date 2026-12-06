# Standard includes and utils to compile into all tests.
set (util_SRCS)

#####################################################
# Don't forget to include output directory, otherwise
# the UI file won't be wrapped!
include_directories(${CMAKE_CURRENT_SOURCE_DIR}
  ${CMAKE_SOURCE_DIR}/tests/core #for render checker class
  ${CMAKE_SOURCE_DIR}/src/test
  ${CMAKE_BINARY_DIR}/src/ui
  ${CMAKE_BINARY_DIR}/src/native
  ${CMAKE_CURRENT_BINARY_DIR}
)
include_directories(SYSTEM
  ${QT_INCLUDE_DIR}
  ${${QT_VERSION_BASE}_3DEXTRA_INCLUDE_DIR}
)


add_subdirectory(sandbox)

set(TESTS
  testqgs3dmapsettings.cpp
  testqgs3drenderersettings.cpp
  testqgsbloomsettings.cpp
  testqgscolorgradingsettings.cpp
  testqgscategorized3drenderer.cpp
  testqgsobj3dutils.cpp
  testqgsskyboxsettings.cpp
  testqgsshadowsettings.cpp
  testqgs3danimationsettings.cpp
  testqgsambientocclusionsettings.cpp
  testqgs3daxissettings.cpp
  testqgs3dterrainsettings.cpp
  testqgsdemterraingenerator.cpp
  testqgsvectorlayer3dtilingsettings.cpp
  testqgscamerapose.cpp
  testqgscrosssection.cpp
  testqgsmesh3dsymbol.cpp
  testqgs3dannotationlayerrendering.cpp
  testqgs3dbackgrounds.cpp
  testqgs3dcameracontroller.cpp
  testqgs3deffects.cpp
  testqgs3dexporter.cpp
  testqgs3dmapscene.cpp
  testqgs3dmaterial.cpp
  testqgs3dmaterialrendering.cpp
  testqgs3drendering.cpp
  testqgs3dshadows.cpp
  testqgs3dsymbolregistry.cpp
  testqgs3dsymbolutils.cpp
  testqgs3dutils.cpp
  testqgsaabb.cpp
  testqgschunkedentity.cpp
  testqgs3dgeometrysymbols.cpp
  testqgsgltf3dutils.cpp
  testqgslayout3dmap.cpp
  testqgsmaterialregistry.cpp
  testqgsmesh3drendering.cpp
  testqgspoint3dsymbol.cpp
  testqgspointcloud3drendering.cpp
  testqgsraycastresult.cpp
  testqgsrulebased3drenderer.cpp
  testqgsrubberband3drendering.cpp
  testqgstessellator.cpp
  testqgstilingscheme.cpp
)


foreach(TESTSRC ${TESTS})
  add_qgis_test(${TESTSRC} MODULE 3d LINKEDLIBRARIES qgis_3d)
endforeach(TESTSRC)

# The private list has no exported symbols, so compile its implementation into
# this focused test instead of exporting implementation details from qgis_3d.
add_qgis_test(testqgschunklist.cpp MODULE 3d)
target_sources(test_3d_chunklist PRIVATE ${CMAKE_SOURCE_DIR}/src/3d/chunks/qgschunklist_p.cpp)
target_include_directories(test_3d_chunklist PRIVATE ${CMAKE_SOURCE_DIR}/src/3d/chunks)

# Ray casting helpers are private, non-exported functions. Compile them into
# the test as well so the same checks work with hidden visibility and on MSVC.
add_qgis_test(testqgsraycastingutils.cpp MODULE 3d LINKEDLIBRARIES qgis_3d)
target_sources(test_3d_raycastingutils PRIVATE ${CMAKE_SOURCE_DIR}/src/3d/qgsraycastingutils.cpp)

# QgsChunkNode is a private implementation detail without exported symbols;
# compile it and its queue entry helper into the focused test.
add_qgis_test(testqgschunknode.cpp MODULE 3d LINKEDLIBRARIES qgis_3d)
target_sources(test_3d_chunknode PRIVATE
  ${CMAKE_SOURCE_DIR}/src/3d/chunks/qgschunkloader.cpp
  ${CMAKE_SOURCE_DIR}/src/3d/chunks/qgschunknode.cpp
  ${CMAKE_SOURCE_DIR}/src/3d/chunks/qgschunklist_p.cpp
)

# QgsTessellateAlgorithm has no export macro; compile it into the test.
add_qgis_test(testqgs3dalgorithms.cpp MODULE 3d LINKEDLIBRARIES qgis_3d)
target_sources(test_3d_3dalgorithms PRIVATE ${CMAKE_SOURCE_DIR}/src/3d/processing/qgsalgorithmtessellate.cpp)

# QgsGlobeUtils is a private helper without exported symbols; compile it into the test.
add_qgis_test(testqgsglobeutils.cpp MODULE 3d LINKEDLIBRARIES qgis_3d)
target_sources(test_3d_globeutils PRIVATE ${CMAKE_SOURCE_DIR}/src/3d/qgsglobeutils_p.cpp)
