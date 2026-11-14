# Shared runtime output layout for every plugin project.
#
# The packages folder must match Consts::Plugins::ConfigFolder in
# include/WECore/def/wedef.h. It is kept out of "plugins/" because Qt uses
# that name for its own deployed plugin binaries (windeployqt).
WE_PACKAGES_DIR = packages
