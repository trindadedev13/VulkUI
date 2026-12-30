# What a program for iOS needs. This file is also in the package.

# iOS only opens a bundle, with an Info.plist that says a few things. The id is
# the one of the program for Apple, like com.example.notes.
function(vulkui_ios_app target id)
  set_target_properties(${target} PROPERTIES
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_INFO_PLIST ${VULKUI_IOS_DIR}/Info.plist.in
    MACOSX_BUNDLE_GUI_IDENTIFIER ${id}
    MACOSX_BUNDLE_BUNDLE_NAME ${target}
    MACOSX_BUNDLE_SHORT_VERSION_STRING 1.0
    MACOSX_BUNDLE_BUNDLE_VERSION 1
    XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER ${id}
    XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "1,2")
endfunction()
