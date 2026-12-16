package io.github.zmathias.arcadelines;

import org.libsdl.app.SDLActivity;

public class ArcadeLinesActivity extends SDLActivity {
    @Override
    protected String[] getLibraries() {
        return new String[] {
            "SDL3",
            "main"
        };
    }
}
