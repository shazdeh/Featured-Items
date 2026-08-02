import skse;
import Shared.GlobalFunc;

class FeaturedItem extends MovieClip {

    /* refs */
    public var ImagePlaceholder_mc:MovieClip;
    public var Name_tf:MovieClip;
    public var Description_tf:MovieClip;

    function FeaturedItem() {
        Shared.GlobalFunc.MaintainTextFormat();
        Key.addListener(this);
    }

	function onLoad() {
        Name_tf.autoSize = 'center';
        Description_tf.autoSize = 'center';
    }

    function render() {
        Name_tf.SetText(_root.config.title, false);
        Description_tf.SetText(_root.config.description, false);
        ImagePlaceholder_mc.loadMovie("../../" + _root.config.imagePath);
        ImagePlaceholder_mc._xscale = ImagePlaceholder_mc._yscale = parseInt(_root.config.scale);
    }

    function onKeyDown() {
        skse.SendModEvent('FeaturedItem_Close');
    }
}