import com.jpexs.decompiler.flash.iggy.IggyCharOffset;
import com.jpexs.decompiler.flash.iggy.IggyFile;
import com.jpexs.decompiler.flash.iggy.IggyFont;
import com.jpexs.decompiler.flash.iggy.IggyShape;
import com.jpexs.decompiler.flash.iggy.IggyShapeNode;
import java.io.File;
import java.text.Normalizer;
import java.util.ArrayList;
import java.util.List;

/** Adds Lithuanian glyphs to the embedded Iggy fonts shared by the game's UI. */
public class RepairIggyFonts {
    private static final String ALPHABET = "ĄČĘĖĮŠŲŪŽąčęėįšųūž";

    private static IggyShape glyph(IggyFont font, char code) {
        int index = font.getCharIndices().getChars().indexOf(code);
        return index < 0 ? null : font.getChars().get(index);
    }

    private static List<IggyShapeNode> caron(IggyFont font, boolean upper) {
        IggyShape donor = glyph(font, upper ? 'Ž' : 'ž');
        List<IggyShapeNode> nodes = donor.getNodes();
        int split = 1;
        while (split < nodes.size() && nodes.get(split).getNodeType() != IggyShapeNode.NODE_TYPE_MOVE) {
            split++;
        }
        // The headline font stores the caron first. Other faces store it last.
        if (nodes.get(0).getTargetY() < glyph(font, upper ? 'Z' : 'z').getMiny()) {
            return nodes.subList(0, split);
        }
        return nodes.subList(split, nodes.size());
    }

    private static IggyShape compose(IggyFont font, IggyFont accentFallback, char base, char mark) {
        IggyShape letter = glyph(font, base);
        boolean below = mark == '\u0328';
        List<IggyShapeNode> accent;
        if (mark == '\u030c') {
            accent = caron(font, Character.isUpperCase(base));
        } else {
            char accentCode = switch (mark) {
                case '\u0328' -> '\u02db';
                case '\u0307' -> '\u02d9';
                case '\u0304' -> '\u00af';
                default -> throw new IllegalArgumentException("Unexpected accent " + mark);
            };
            IggyShape accentGlyph = glyph(font, accentCode);
            if (accentGlyph == null) {
                accentGlyph = glyph(accentFallback, accentCode);
            }
            accent = accentGlyph.getNodes();
        }
        if (accent.isEmpty()) {
            throw new IllegalStateException("Missing accent outline");
        }
        float left = Float.POSITIVE_INFINITY;
        float right = Float.NEGATIVE_INFINITY;
        float top = Float.POSITIVE_INFINITY;
        float bottom = Float.NEGATIVE_INFINITY;
        for (IggyShapeNode node : accent) {
            left = Math.min(left, node.getTargetX());
            right = Math.max(right, node.getTargetX());
            top = Math.min(top, node.getTargetY());
            bottom = Math.max(bottom, node.getTargetY());
        }
        float center = (letter.getMinx() + letter.getMaxx()) / 2;
        if (below && base != 'I' && base != 'i') {
            center = letter.getMaxx() - (letter.getMaxx() - letter.getMinx()) * .16f;
        }
        float dx = center - (below ? left + (right - left) * .55f : (right + left) / 2);
        float dy = below ? letter.getMaxy() - .02f - top : letter.getMiny() - .04f - bottom;
        List<IggyShapeNode> nodes = new ArrayList<>(letter.getNodes());
        for (int i = 0; i < accent.size(); i++) {
            IggyShapeNode source = accent.get(i);
            int type = i == 0 ? IggyShapeNode.NODE_TYPE_MOVE : source.getNodeType();
            nodes.add(new IggyShapeNode(source.getTargetX() + dx, source.getTargetY() + dy,
                    source.getControlX() + dx, source.getControlY() + dy, type, 0, false));
        }
        return new IggyShape(Math.min(letter.getMinx(), left + dx), Math.min(letter.getMiny(), top + dy),
                Math.max(letter.getMaxx(), right + dx), Math.max(letter.getMaxy(), bottom + dy), nodes);
    }

    private static void extend(IggyFont font, IggyFont accentFallback) {
        List<Character> codes = font.getCharIndices().getChars();
        for (char code : ALPHABET.toCharArray()) {
            if (codes.contains(code)) {
                continue;
            }
            String decomposed = Normalizer.normalize(String.valueOf(code), Normalizer.Form.NFD);
            char base = decomposed.charAt(0);
            int baseIndex = codes.indexOf(base);
            IggyShape shape = compose(font, accentFallback, base, decomposed.charAt(1));
            IggyCharOffset offset = font.getCharOffsets().get(baseIndex);
            float advance = font.getCharAdvances().getScales().get(baseIndex);
            int index = 0;
            while (index < codes.size() && codes.get(index) < code) {
                index++;
            }
            font.getChars().add(index, shape);
            font.getCharOffsets().add(index, new IggyCharOffset(
                    offset.isChar1() ? 1 : 0, offset.isChar2() ? 1 : 0, offset.getXscale(), offset.getYscale()));
            font.getCharAdvances().getScales().add(index, advance);
            codes.add(index, code);
        }
        font.setCharCount(codes.size());
        font.setCharCount2(codes.size());
    }

    public static void main(String[] args) throws Exception {
        IggyFile library = new IggyFile(args[0]);
        List<IggyFont> fonts = library.getSwf().getFonts();
        if (fonts.size() != 3) {
            throw new IllegalStateException("Expected three shared Iggy fonts");
        }
        IggyFont fallback = fonts.getFirst();
        for (IggyFont font : fonts) {
            extend(font, fallback);
        }
        library.saveTo(new File(args[1]));
        var rebuilt = new IggyFile(args[1]).getSwf().getFonts();
        if (rebuilt.size() != fonts.size()) {
            throw new IllegalStateException("Font library failed to round-trip");
        }
        for (IggyFont font : rebuilt) {
            for (char code : ALPHABET.toCharArray()) {
                IggyShape shape = glyph(font, code);
                if (shape == null || shape.getNodes().isEmpty()) {
                    throw new IllegalStateException("Missing glyph " + code + " in " + font.getName());
                }
            }
            System.out.printf("%s: %d glyphs%n", font.getName(), font.getCharacterCount());
        }
    }
}
