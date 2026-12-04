# ps_storage（VSCode platform/storage 对位）：运行态/窗口状态的键值落点。
# 与 configuration 分开：settings.json 只放用户可编辑配置，UI 运行态走这里。
# 对位基准 AbstractStorageService + IStorage 后端骨架：通用逻辑下沉到抽象基类，
# 具体 StorageService 只实现钩子；IStorage/AbstractStorageService/FileStorage 用 Qt signal
# 承载基准事件，故本目标开启 AUTOMOC。
add_library(ps_storage STATIC
    common/storage.h
    common/storageBackend.h
    common/abstractStorageService.h
    common/abstractStorageService.cpp
    common/fileStorage.h
    common/fileStorage.cpp
    common/storageService.h
    common/storageService.cpp
)
target_include_directories(ps_storage PUBLIC ${CMAKE_SOURCE_DIR}/src/minimal)
target_link_libraries(ps_storage PUBLIC Qt6::Core ps_foundation ps_instantiation)
set_target_properties(ps_storage PROPERTIES AUTOMOC ON)
