package com.nebby.moon

import android.app.Activity
import android.app.AlertDialog
import android.content.Intent
import android.content.res.Configuration
import android.graphics.Color
import android.graphics.Typeface
import android.graphics.drawable.GradientDrawable
import android.os.Bundle
import android.view.Gravity
import android.view.View
import android.view.ViewGroup
import android.widget.*
import java.io.File

/** Android launcher using the desktop Nebby palette, artwork and library layout. */
class MoonActivity : Activity() {
    companion object {
        private const val PICK_CXI = 1001
        private const val PROFILE = "{\"name\":\"Pokémon Moon\",\"program_id\":\"0004000000175E00\",\"region\":\"EUR\",\"revision\":\"base v1.0\",\"code_sha256\":\"fbe0ce6da21542542f49645fff78ba1b7e5e7cc172ce4daceeb5c26ab54adba1\",\"stack_top\":268435456}"
    }
    private val bg = Color.rgb(20,18,33)
    private val panel = Color.rgb(27,25,46)
    private val lilac = Color.rgb(192,165,243)
    private val muted = Color.rgb(162,155,181)
    private var busy = false
    private var message = "Ready to play"
    private var selected = "moon"
    private val preferences get() = getSharedPreferences("nebby_ui", MODE_PRIVATE)
    private fun dp(value: Int) = (value * resources.displayMetrics.density).toInt()
    private fun shape(color: Int, radius: Int = 16, border: Int = Color.TRANSPARENT) =
        GradientDrawable().apply { setColor(color); cornerRadius=dp(radius).toFloat(); setStroke(dp(1),border) }
    private fun text(value: String, size: Float=14f, color: Int=Color.WHITE, bold: Boolean=false) = TextView(this).apply {
        text=value; textSize=size; setTextColor(color)
        if(bold) typeface=Typeface.create("sans-serif",Typeface.BOLD)
    }
    private fun column() = LinearLayout(this).apply { orientation=LinearLayout.VERTICAL }
    private fun button(value: String, primary: Boolean=false, action: () -> Unit) = Button(this).apply {
        text=value; isAllCaps=false; textSize=14f; setTextColor(Color.WHITE)
        background=shape(if(primary) Color.rgb(90,66,211) else Color.rgb(42,37,64),12)
        setPadding(dp(16),dp(5),dp(16),dp(5)); minHeight=dp(46)
        setOnClickListener { action() }
    }
    private fun LinearLayout.addSpaced(view: View, height: Int=ViewGroup.LayoutParams.WRAP_CONTENT) {
        addView(view,LinearLayout.LayoutParams(-1,if(height<0)height else dp(height)).apply { bottomMargin=dp(12) })
    }
    override fun onCreate(state: Bundle?) { super.onCreate(state); selected=state?.getString("selected") ?: intent.getStringExtra("selected") ?: "moon"; render() }
    override fun onSaveInstanceState(state: Bundle) { state.putString("selected",selected); super.onSaveInstanceState(state) }
    override fun onConfigurationChanged(config: Configuration) { super.onConfigurationChanged(config); render() }
    override fun onResume() { super.onResume(); render() }

    private fun moonAvailable() = android.os.Build.VERSION.SDK_INT >= 29 &&
        File(applicationInfo.nativeLibraryDir,"libmoon_android.so").isFile

    private fun pokopiaReady() = File(applicationInfo.nativeLibraryDir,"libpokopia.so").isFile &&
        File(filesDir,"pokopia/exefs/main").isFile && File(filesDir,"pokopia/romfs/romfs.bin").isFile

    private fun pokopiaLowEnd() = File(filesDir,"pokopia/runtime/low-graphics").let {
        if(it.exists()) it.readText().trim()!="0" else true
    }
    private fun setPokopiaLowEnd(enabled: Boolean) {
        val runtime=File(filesDir,"pokopia/runtime").apply { mkdirs() }
        // The runtime defaults to low-end when neither file exists, so write
        // both explicitly: the switch is the user's persisted choice.
        File(runtime,"low-graphics").writeText(if(enabled)"1" else "0")
        File(runtime,"render-scale").writeText(if(enabled)"0.25" else "0.5")
    }

    private fun violetReady() = File(applicationInfo.nativeLibraryDir,"libnemo.so").isFile &&
        File(filesDir,"nemo/game/exefs/main").isFile && File(filesDir,"nemo/game/romfs").isDirectory

    private fun render() {
        val wide = resources.configuration.screenWidthDp >= 600
        val root=LinearLayout(this).apply { orientation=if(wide) LinearLayout.HORIZONTAL else LinearLayout.VERTICAL; setBackgroundColor(bg) }
        val sidebar=column().apply { setPadding(dp(18),dp(20),dp(18),dp(12)); setBackgroundColor(Color.rgb(23,21,38)) }
        val brand=LinearLayout(this).apply { gravity=Gravity.CENTER_VERTICAL }
        brand.addView(ImageView(this).apply { setImageResource(R.drawable.nebby_brand); contentDescription="Nebby" },LinearLayout.LayoutParams(dp(46),dp(46)))
        brand.addView(text("NEBBY",26f,lilac,true),LinearLayout.LayoutParams(-2,-2).apply { leftMargin=dp(10) })
        sidebar.addSpaced(brand)
        if(wide) sidebar.addSpaced(text("LIBRARY",11f,lilac,true))
        val games=LinearLayout(this).apply { orientation=if(wide) LinearLayout.VERTICAL else LinearLayout.HORIZONTAL }
        for((id,name,sub) in listOf(Triple("moon","Pokémon Moon",if(!moonAvailable())"Runtime unavailable" else if(imported())"Imported · Native" else "Import game"), Triple("alpha","Alpha Sapphire","Coming to Android"), Triple("pokopia","Pokémon Pokopia",if(pokopiaReady())"Imported · Native ARM64" else "Android port in progress"), Triple("violet","Pokémon Violet",if(violetReady())"Imported · Nemo" else "Android preview"))) {
            val item=column().apply {
                setPadding(dp(12),dp(12),dp(8),dp(12))
                background=shape(if(selected==id) Color.rgb(48,39,73) else Color.rgb(29,27,44),12,if(selected==id) lilac else Color.TRANSPARENT)
                if(id=="pokopia") addView(ImageView(this@MoonActivity).apply {
                    setImageResource(R.drawable.pokopia_cover)
                    contentDescription="Pokémon Pokopia icon"
                    scaleType=ImageView.ScaleType.FIT_CENTER
                },LinearLayout.LayoutParams(-1,dp(48)).apply { bottomMargin=dp(6) })
                addView(text(name,if(wide)14f else 12f,if(id=="moon")Color.WHITE else muted,true))
                addView(text(sub,10f,if(id=="moon"&&imported())Color.rgb(124,207,185) else muted))
                setOnClickListener { selected=id;render() }
            }
            games.addView(item,LinearLayout.LayoutParams(if(wide)-1 else 0,-2,if(wide)0f else 1f).apply {
                if(wide) bottomMargin=dp(9) else rightMargin=dp(5)
            })
        }
        sidebar.addSpaced(games)
        if(wide) {
            sidebar.addView(View(this),LinearLayout.LayoutParams(1,0,1f))
            sidebar.addSpaced(button("Settings") { showSettings() })
        }
        root.addView(sidebar,LinearLayout.LayoutParams(if(wide)dp(220) else -1,if(wide)-1 else -2))
        val content=column().apply { setPadding(dp(if(wide)24 else 18),dp(20),dp(if(wide)24 else 18),dp(20)) }
        val scroll=ScrollView(this).apply { isFillViewport=true; addView(content) }
        root.addView(scroll,LinearLayout.LayoutParams(if(wide)0 else -1,if(wide)-1 else 0,1f))
        val heading=LinearLayout(this).apply { gravity=Gravity.CENTER_VERTICAL }
        heading.addView(text("Your library",20f,Color.WHITE,true),LinearLayout.LayoutParams(0,-2,1f))
        heading.addView(button("Settings") { showSettings() })
        content.addSpaced(heading)
        if(selected=="pokopia") {
            content.addSpaced(ImageView(this).apply {
                setImageResource(R.drawable.pokopia_hero)
                contentDescription="Pokémon Pokopia banner"
                scaleType=ImageView.ScaleType.FIT_CENTER
                background=shape(panel,12)
            },180)
            content.addSpaced(text("Pokémon Pokopia",28f,lilac,true))
            content.addSpaced(text("Native Switch 2 · Android development",18f,Color.WHITE,true))
            content.addSpaced(text(if(pokopiaReady()) "Private game data imported. Native ARM64 runtime ready for boot testing." else "Requires your owned Pokopia data and the ARM64 library.",14f,muted))
            content.addSpaced(button("▶  Play Pokopia",true) {
                startActivity(Intent().setClassName(this,"com.nebby.moon.PokopiaGameActivity"))
            }.apply { isEnabled=pokopiaReady();alpha=if(isEnabled)1f else .4f })
            val lowEnd=pokopiaLowEnd()
            val lowRow=LinearLayout(this).apply { orientation=LinearLayout.HORIZONTAL; gravity=Gravity.CENTER_VERTICAL }
            lowRow.addView(text("Low-end performance mode",15f,Color.WHITE,true),LinearLayout.LayoutParams(0,-2,1f))
            lowRow.addView(Switch(this).apply {
                isChecked=lowEnd
                setOnCheckedChangeListener { _, checked ->
                    setPokopiaLowEnd(checked)
                    message=if(checked) "Low-end mode saved · restart Pokopia to apply" else "Balanced mode saved · restart Pokopia to apply"
                    render()
                }
            })
            content.addSpaced(lowRow)
            val shadowFile=File(filesDir,"pokopia/runtime/no-shadows")
            val shadowRow=LinearLayout(this).apply { orientation=LinearLayout.HORIZONTAL; gravity=Gravity.CENTER_VERTICAL }
            shadowRow.addView(text("Disable shadows",15f,Color.WHITE,true),LinearLayout.LayoutParams(0,-2,1f))
            shadowRow.addView(Switch(this).apply {
                isChecked=shadowFile.exists() && shadowFile.readText().trim()=="1"
                setOnCheckedChangeListener { _, checked ->
                    shadowFile.parentFile?.mkdirs();shadowFile.writeText(if(checked)"1" else "0")
                    message="Shadow setting saved · restart Pokopia to apply"
                }
            })
            content.addSpaced(shadowRow)

            val scale=File(filesDir,"pokopia/runtime/render-scale").let {
                if(it.exists()) it.readText().trim() else if(lowEnd) "0.25" else "0.5"
            }
            content.addSpaced(text(if(lowEnd) "$scale× internal resolution, earlier texture eviction, lower model detail." else "$scale× internal resolution, original texture and model detail.",12f,muted))
            content.addSpaced(button("Touch controls") { showControls() })
            content.addSpaced(text("Pokopia uses its own save profile. Stock Vulkan driver; gameplay is under development.",12f,muted))
            setContentView(root); return
        }
        if(selected=="violet") {
            content.addSpaced(text("Pokémon Violet",28f,lilac,true))
            content.addSpaced(text("Nemo · Android preview",18f,Color.WHITE,true))
            content.addSpaced(text(if(violetReady()) "Your extracted game is ready on this device." else "Requires the Nemo ARM64 runtime and your extracted game in Nebby's private storage.",14f,muted))
            content.addSpaced(button("▶  Play Violet",true) {
                startActivity(Intent().setClassName(this,"com.nebby.moon.VioletGameActivity"))
            }.apply { isEnabled=violetReady();alpha=if(isEnabled)1f else .4f })
            content.addSpaced(button("Touch controls") { showControls() })
            content.addSpaced(text("Violet saves are stored separately from Moon.",12f,muted))
            setContentView(root); return
        }
        if(selected!="moon") {
            content.addSpaced(text(if(selected=="alpha")"Pokémon Alpha Sapphire" else "Pokémon Violet",28f,lilac,true))
            content.addSpaced(text("Coming to Android",18f,Color.WHITE,true))
            content.addSpaced(text("Moon is available now. More games will follow as their Android runtimes are ready.",14f,muted))
            content.addSpaced(button("Back to Moon",true) { selected="moon";render() })
            setContentView(root); return
        }
        val hero=FrameLayout(this).apply { background=shape(Color.rgb(17,23,51)); clipToOutline=true }
        hero.addView(ImageView(this).apply { setImageResource(R.drawable.moon_hero); scaleType=ImageView.ScaleType.CENTER_CROP; importantForAccessibility=View.IMPORTANT_FOR_ACCESSIBILITY_NO },FrameLayout.LayoutParams(-1,-1))
        hero.addView(View(this).apply { background=GradientDrawable(GradientDrawable.Orientation.LEFT_RIGHT,intArrayOf(Color.argb(235,17,23,51),Color.argb(70,17,23,51))) },FrameLayout.LayoutParams(-1,-1))
        val title=column().apply { setPadding(dp(22),dp(24),dp(16),dp(20)); gravity=Gravity.BOTTOM }
        title.addView(text("NATIVE · NINTENDO 3DS",11f,Color.rgb(135,213,230),true))
        title.addView(text("Pokémon Moon",if(wide)34f else 29f,Color.WHITE,true))
        title.addView(text("EUR / base v1.0",13f,Color.rgb(210,215,235)))
        hero.addView(title,FrameLayout.LayoutParams(-1,-1))
        content.addSpaced(hero,180)
        val cards=LinearLayout(this).apply { orientation=if(wide)LinearLayout.HORIZONTAL else LinearLayout.VERTICAL }
        fun card(title: String): LinearLayout = column().apply {
            setPadding(dp(18),dp(16),dp(18),dp(16)); background=shape(panel)
            addSpaced(text(title,18f,Color.WHITE,true))
        }
        val play=card("Play & library")
        play.addSpaced(text(if(!moonAvailable())"Launcher ready · Moon runtime unavailable" else if(imported())"●  Ready to play" else "○  Game not imported",13f,if(imported())Color.rgb(124,207,185) else muted))
        play.addSpaced(button("▶  Play",true) { launchGame() }.apply { isEnabled=moonAvailable()&&imported()&&!busy;alpha=if(isEnabled)1f else .4f })
        play.addSpaced(button(if(busy)"Importing…" else "Import game") { pickCxi() }.apply { isEnabled=moonAvailable()&&!busy })
        play.addSpaced(text(if(moonAvailable()) "Your saves stay on this device." else "Moon needs 64-bit Android 10 or newer and Vulkan. This tablet supports the launcher.",12f,muted))
        val display=card("Graphics & controls")
        display.addSpaced(text(if(moonAvailable()) "Native Vulkan · Auto-fit display" else "Desktop layout · Tablet display",13f,lilac))
        display.addSpaced(text("Touch controls",14f,Color.WHITE,true))
        display.addSpaced(text("Thumbstick, D-pad and multi-touch buttons. Adjust their size and opacity to suit your grip.",13f,muted))
        display.addSpaced(button("Customize controls") { showControls() })
        display.addSpaced(button("Mods · Camera & single screen") { ModSettings.show(this) })
        for(c in listOf(play,display)) cards.addView(c,LinearLayout.LayoutParams(if(wide)0 else -1,-2,if(wide)1f else 0f).apply { rightMargin=if(wide)dp(12) else 0;bottomMargin=dp(12) })
        content.addSpaced(cards)
        val footer=LinearLayout(this).apply { gravity=Gravity.CENTER_VERTICAL }
        footer.addView(text(message,12f,muted),LinearLayout.LayoutParams(0,-2,1f))
        footer.addView(button("View log") { showLog() })
        content.addSpaced(footer)
        setContentView(root)
    }
    private fun imported()=devCxiPath().let { it.isNotEmpty()&&File(it).isFile }
    private fun pickCxi() { startActivityForResult(Intent(Intent.ACTION_OPEN_DOCUMENT).apply { addCategory(Intent.CATEGORY_OPENABLE);type="*/*";addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION) },PICK_CXI) }
    @Deprecated("Activity result API retained for this Activity")
    override fun onActivityResult(requestCode: Int,resultCode: Int,data: Intent?) {
        super.onActivityResult(requestCode,resultCode,data)
        if(requestCode!=PICK_CXI||resultCode!=RESULT_OK)return
        val uri=data?.data?:return
        busy=true;message="Importing game…";render()
        Thread {
            val pending=File(filesDir,"dev-import.cxi.pending")
            val result=runCatching {
                contentResolver.openInputStream(uri)?.use { input -> pending.outputStream().use { input.copyTo(it) } } ?: error("Cannot read selected game")
                require(pending.length()>0) { "Selected file is empty" }
                val dest=File(filesDir,"dev-import.cxi")
                check(pending.renameTo(dest)) { "Could not finish import" }
                getSharedPreferences("nebby_dev",MODE_PRIVATE).edit().putString("cxi_path",dest.absolutePath).commit()
            }
            pending.delete()
            runOnUiThread { if(!isDestroyed) {busy=false;message=result.fold({"Game imported"},{"Import failed: ${it.message}"});render()} }
        }.start()
    }
    private fun devCxiPath():String {
        getSharedPreferences("nebby_dev",MODE_PRIVATE).getString("cxi_path",null)?.let { return it }
        return runCatching { org.json.JSONObject(File(getExternalFilesDir(null),"local.dev.json").readText()).getString("cxi_path") }.getOrDefault("")
    }
    private fun launchGame() {
        if(!moonAvailable()||!imported()||busy)return
        runCatching {
            val profile=File(filesDir,"moon-profile.json")
            if(!profile.exists())profile.writeText(PROFILE)
            startActivity(Intent().setClassName(this,"com.nebby.moon.MoonGameActivity").apply {
                putExtra("cxi_path",devCxiPath())
                putExtra("profile_path",profile.absolutePath)
            })
        }.onFailure { message="Could not launch: ${it.message}";render() }
    }
    private fun showSettings() {
        AlertDialog.Builder(this).setTitle("Nebby settings").setItems(arrayOf("Touch controls","Mods","View runtime log","About Nebby")) {_,which->when(which) {
            0->showControls();1->ModSettings.show(this);2->showLog();3->AlertDialog.Builder(this).setTitle("Nebby for Android").setMessage("Nebby game library for Android.\n\nYour games and saves remain in Nebby's private storage.").setPositiveButton("Done",null).show()
        }}.setNegativeButton("Close",null).show()
    }
    private fun showControls() { ControlSettings.show(this) }
    private fun showLog() {
        val log=File(filesDir,"moon-boot.log")
        val body=runCatching { java.io.RandomAccessFile(log,"r").use {f->f.seek((f.length()-24000).coerceAtLeast(0));val bytes=ByteArray((f.length()-f.filePointer).toInt());f.readFully(bytes);bytes.toString(Charsets.UTF_8)} }.getOrDefault("No game log yet.")
        val view=text(body,11f,muted).apply {setPadding(dp(16),dp(8),dp(16),dp(8));setTextIsSelectable(true);typeface=Typeface.MONOSPACE}
        AlertDialog.Builder(this).setTitle("Runtime log").setView(ScrollView(this).apply {addView(view)}).setPositiveButton("Done",null).show()
    }
    object Hid {
        const val BUTTON_A=1 shl 0;const val BUTTON_B=1 shl 1;const val BUTTON_SELECT=1 shl 2;const val BUTTON_START=1 shl 3
        const val BUTTON_RIGHT=1 shl 4;const val BUTTON_LEFT=1 shl 5;const val BUTTON_UP=1 shl 6;const val BUTTON_DOWN=1 shl 7
        const val BUTTON_R=1 shl 8;const val BUTTON_L=1 shl 9;const val BUTTON_X=1 shl 10;const val BUTTON_Y=1 shl 11
    }
}
