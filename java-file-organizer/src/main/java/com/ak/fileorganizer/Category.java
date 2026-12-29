package com.ak.fileorganizer;

import java.util.Locale;
import java.util.Map;
import java.util.Set;

/** File categories by extension. Custom rules can override these. */
public enum Category {
    IMAGES("Images", Set.of("jpg","jpeg","png","gif","bmp","webp","svg","ico","tiff","heic")),
    DOCUMENTS("Documents", Set.of("pdf","doc","docx","txt","md","rtf","odt","xls","xlsx","ppt","pptx","csv")),
    AUDIO("Audio", Set.of("mp3","wav","flac","ogg","m4a","aac")),
    VIDEO("Video", Set.of("mp4","mkv","mov","avi","webm","wmv")),
    ARCHIVES("Archives", Set.of("zip","rar","7z","tar","gz","bz2","xz")),
    CODE("Code", Set.of("java","py","js","ts","html","css","c","cpp","h","json","xml","sh","rs","go")),
    APPS("Apps", Set.of("exe","msi","dmg","apk","deb","rpm","jar")),
    OTHERS("Others", Set.of());

    private final String folder;
    private final Set<String> extensions;

    Category(String folder, Set<String> extensions) {
        this.folder = folder;
        this.extensions = extensions;
    }

    public String folder() { return folder; }

    public static String extensionOf(String fileName) {
        int dot = fileName.lastIndexOf('.');
        if (dot <= 0 || dot == fileName.length() - 1) return "";
        return fileName.substring(dot + 1).toLowerCase(Locale.ROOT);
    }

    public static Category of(String fileName, Map<String, String> customRules) {
        String ext = extensionOf(fileName);
        if (customRules != null && customRules.containsKey(ext)) {
            // Custom folder name is handled by caller via customRules; map to OTHERS marker
            return OTHERS;
        }
        for (Category c : values()) {
            if (c.extensions.contains(ext)) return c;
        }
        return OTHERS;
    }

    /** Destination folder name, honouring custom extension -> folder rules. */
    public static String folderFor(String fileName, Map<String, String> customRules) {
        String ext = extensionOf(fileName);
        if (customRules != null && customRules.containsKey(ext)) {
            return customRules.get(ext);
        }
        return of(fileName, null).folder();
    }
}
