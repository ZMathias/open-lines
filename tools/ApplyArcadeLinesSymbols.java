// Apply verified Arcade Lines symbols and vtable labels from docs/re/symbols.json.
//@category ArcadeLines

import com.google.gson.JsonArray;
import com.google.gson.JsonElement;
import com.google.gson.JsonObject;
import com.google.gson.JsonParser;

import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.CodeUnit;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.SourceType;

import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Paths;

public class ApplyArcadeLinesSymbols extends GhidraScript {

    @Override
    protected void run() throws Exception {
        String[] args = getScriptArgs();
        if (args.length < 1) {
            printerr("Usage: ApplyArcadeLinesSymbols.java <path-to-symbols.json>");
            return;
        }
        String text = new String(Files.readAllBytes(Paths.get(args[0])), StandardCharsets.UTF_8);
        JsonObject root = JsonParser.parseString(text).getAsJsonObject();

        if (root.has("binary_sha256")) {
            String expectedSha = root.get("binary_sha256").getAsString().trim();
            String actualSha = currentProgram.getExecutableSHA256();
            if (actualSha != null && !actualSha.isEmpty() &&
                !actualSha.equalsIgnoreCase(expectedSha)) {
                printerr("Program SHA-256 mismatch: expected " + expectedSha + ", got " + actualSha);
                return;
            }
        }
        if (root.has("image_base")) {
            Address expectedBase = toAddr(root.get("image_base").getAsString().trim());
            Address actualBase = currentProgram.getImageBase();
            if (actualBase != null && !actualBase.equals(expectedBase)) {
                printerr("Image base mismatch: expected " + expectedBase + ", got " + actualBase);
                return;
            }
        }

        JsonArray functions = root.getAsJsonArray("functions");
        JsonArray vtables = root.getAsJsonArray("vtables");
        if (functions == null || vtables == null) {
            printerr("Invalid symbols.json layout: missing functions or vtables array");
            return;
        }

        int fnApplied = 0;
        for (JsonElement elem : functions) {
            JsonObject obj = elem.getAsJsonObject();
            Address addr = toAddr(obj.get("address").getAsString());
            String name = obj.get("name").getAsString();
            String comment = obj.has("comment") ? obj.get("comment").getAsString() : "";

            if (getInstructionAt(addr) == null) {
                disassemble(addr);
            }
            Function fn = getFunctionAt(addr);
            if (fn == null) {
                fn = createFunction(addr, name);
            } else {
                fn.setName(name, SourceType.USER_DEFINED);
            }
            if (fn != null) {
                fn.setComment(comment);
            } else {
                createLabel(addr, name, true, SourceType.USER_DEFINED);
            }
            setPlateComment(addr, comment);
            fnApplied++;
        }

        int vtApplied = 0;
        for (JsonElement elem : vtables) {
            JsonObject obj = elem.getAsJsonObject();
            Address addr = toAddr(obj.get("address").getAsString());
            String name = obj.get("name").getAsString();
            createLabel(addr, name, true, SourceType.USER_DEFINED);
            currentProgram.getListing().setComment(addr, CodeUnit.PLATE_COMMENT, name);
            vtApplied++;
        }

        println("Applied " + fnApplied + " functions and " + vtApplied + " vtable labels.");
    }
}
