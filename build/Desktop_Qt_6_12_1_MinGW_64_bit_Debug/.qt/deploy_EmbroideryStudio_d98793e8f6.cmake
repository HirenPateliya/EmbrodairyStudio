include("D:/appdevelopment/EmbroideryStudio/build/Desktop_Qt_6_12_1_MinGW_64_bit_Debug/.qt/QtDeploySupport.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/EmbroideryStudio-plugins.cmake" OPTIONAL)
set(__QT_DEPLOY_I18N_CATALOGS "qtbase")

qt6_deploy_runtime_dependencies(
    EXECUTABLE "D:/appdevelopment/EmbroideryStudio/build/Desktop_Qt_6_12_1_MinGW_64_bit_Debug/EmbroideryStudio.exe"
    GENERATE_QT_CONF
)
