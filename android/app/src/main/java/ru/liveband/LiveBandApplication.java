package ru.liveband;

import android.content.res.AssetManager;

import com.rmsl.juce.JuceApp;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;

/** Installs the bundled SFZ/MIDI assets into a filesystem location that sfizz can read. */
public final class LiveBandApplication extends JuceApp {
    // Bump this whenever bundled SFZ files change so an installed app refreshes
    // its private copy instead of continuing to use stale assets.
    private static final String ASSET_VERSION = ".liveband-assets-v2";

    @Override
    public void onCreate() {
        installBundledAssets();
        super.onCreate();
    }

    private void installBundledAssets() {
        File destination = new File(getApplicationInfo().dataDir, "assets");
        File marker = new File(destination, ASSET_VERSION);
        if (marker.isFile())
            return;

        try {
            copyAssetTree("", destination);
            if (!marker.createNewFile())
                throw new IOException("Could not create the asset marker");
        } catch (IOException ignored) {
            // Native code will report the missing instruments in the app diagnostics.
        }
    }

    private void copyAssetTree(String assetPath, File destination) throws IOException {
        AssetManager manager = getAssets();
        String[] children = manager.list(assetPath);
        if (children == null || children.length == 0) {
            copyAssetFile(assetPath, destination);
            return;
        }

        if (!destination.exists() && !destination.mkdirs())
            throw new IOException("Could not create " + destination);

        for (String child : children) {
            String childPath = assetPath.isEmpty() ? child : assetPath + "/" + child;
            copyAssetTree(childPath, new File(destination, child));
        }
    }

    private void copyAssetFile(String assetPath, File destination) throws IOException {
        File parent = destination.getParentFile();
        if (parent != null && !parent.exists() && !parent.mkdirs())
            throw new IOException("Could not create " + parent);

        try (InputStream input = getAssets().open(assetPath);
             FileOutputStream output = new FileOutputStream(destination)) {
            byte[] buffer = new byte[64 * 1024];
            int count;
            while ((count = input.read(buffer)) != -1)
                output.write(buffer, 0, count);
        }
    }
}
