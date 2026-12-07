TEMPLATE = subdirs

SUBDIRS += \
    server \
    client

# 服务器与客户端只共享 common 目录下的头文件，不产生库依赖
