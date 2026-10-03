package org.nebby.android;
import android.app.Activity;
import android.os.Bundle;
import android.content.Intent;
import android.content.pm.ShortcutInfo;
import android.content.pm.ShortcutManager;
import android.graphics.drawable.Icon;
import android.net.Uri;
import android.widget.*;
import org.json.*;
import java.io.*;
import java.nio.file.*;

public final class MainActivity extends Activity {
    private JSONArray games=new JSONArray();
    private LinearLayout layout;
    private File libraryFile(){return new File(getFilesDir(),"library.json");}
    @Override public void onCreate(Bundle saved){super.onCreate(saved);load();show();direct(getIntent());}
    @Override public void onNewIntent(Intent intent){super.onNewIntent(intent);setIntent(intent);load();direct(intent);}
    private void load(){try {games=new JSONArray(new String(Files.readAllBytes(libraryFile().toPath()),java.nio.charset.StandardCharsets.UTF_8));}catch(Exception ignored){games=new JSONArray();}}
    private void show(){
        layout=new LinearLayout(this);layout.setOrientation(LinearLayout.VERTICAL);layout.setPadding(32,32,32,32);setContentView(layout);
        TextView title=new TextView(this);title.setText("NEBBY\nYour journey, recompiled.");title.setTextSize(28);layout.addView(title);
        button("Import Game",()->{Intent pick=new Intent(Intent.ACTION_OPEN_DOCUMENT);pick.setType("*/*");pick.addCategory(Intent.CATEGORY_OPENABLE);startActivityForResult(pick,1);});
        TextView resolution=new TextView(this);resolution.setText("Internal render scale (next launch)");layout.addView(resolution);
        Spinner scale=new Spinner(this);scale.setAdapter(new ArrayAdapter<>(this,android.R.layout.simple_spinner_dropdown_item,new String[]{"1x native","2x native"}));
        scale.setSelection(getPreferences(0).getInt("render_scale",1)-1);scale.setOnItemSelectedListener(new android.widget.AdapterView.OnItemSelectedListener(){
            public void onItemSelected(android.widget.AdapterView<?> parent,android.view.View view,int position,long id){getPreferences(0).edit().putInt("render_scale",position+1).apply();}
            public void onNothingSelected(android.widget.AdapterView<?> parent){}
        });layout.addView(scale);
        if(games.length()==0){TextView t=new TextView(this);t.setText("Pokémon Moon — import your decrypted EUR v1.0 dump");layout.addView(t);}
        for(int i=0;i<games.length();i++){JSONObject entry=games.optJSONObject(i);if(entry==null)continue;
            button("Play "+entry.optString("display_name"),()->play(entry));
            button("Create Home Screen Shortcut",()->shortcut(entry));
        }
    }
    private void button(String text,Runnable action){Button b=new Button(this);b.setText(text);b.setOnClickListener(v->action.run());layout.addView(b);}
    private void error(String text){new android.app.AlertDialog.Builder(this).setMessage(text).setPositiveButton("OK",null).show();}
    private void play(JSONObject entry){
        if(!new File(entry.optString("game_path")).isFile()){error("Imported game is missing; import it again.");return;}
        try {entry.put("last_played",System.currentTimeMillis()/1000);File pending=new File(getFilesDir(),"library.json.pending");
            Files.write(pending.toPath(),games.toString().getBytes(java.nio.charset.StandardCharsets.UTF_8));Files.move(pending.toPath(),libraryFile().toPath(),StandardCopyOption.REPLACE_EXISTING);
        }catch(Exception ignored){}
        Intent launch=new Intent(this,GameActivity.class);launch.putExtra("game",entry.toString());launch.putExtra("render_scale",getPreferences(0).getInt("render_scale",1));startActivity(launch);
    }
    private void direct(Intent intent){Uri uri=intent.getData();if(uri==null||!"nebby".equals(uri.getScheme())||!"launch".equals(uri.getHost()))return;
        String id=uri.getLastPathSegment();for(int i=0;i<games.length();i++){JSONObject entry=games.optJSONObject(i);if(entry!=null&&entry.optString("title_id").equals(id)){play(entry);return;}}
        error("This shortcut's game is not imported.");
    }
    private void shortcut(JSONObject entry){ShortcutManager manager=getSystemService(ShortcutManager.class);
        if(manager==null||!manager.isRequestPinShortcutSupported()){error("This launcher does not support pinned shortcuts.");return;}
        String id=entry.optString("title_id");Intent intent=new Intent(Intent.ACTION_VIEW,Uri.parse("nebby://launch/"+id),this,MainActivity.class);
        manager.requestPinShortcut(new ShortcutInfo.Builder(this,id+":default").setShortLabel(entry.optString("display_name"))
            .setIcon(Icon.createWithResource(this,R.drawable.nebby_icon)).setIntent(intent).build(),null);
    }
    @Override public void onActivityResult(int request,int result,Intent data){super.onActivityResult(request,result,data);
        if(request!=1||result!=RESULT_OK||data==null||data.getData()==null)return;
        Uri uri=data.getData();Toast.makeText(this,"Importing and verifying game…",Toast.LENGTH_LONG).show();
        new Thread(()->{File pending=new File(getFilesDir(),"game-import.pending");try {
            try(InputStream in=getContentResolver().openInputStream(uri);OutputStream out=new FileOutputStream(pending)){if(in==null)throw new IOException("Cannot read selected document");byte[] buffer=new byte[1024*1024];int count;while((count=in.read(buffer))!=-1)out.write(buffer,0,count);}
            JSONObject entry=new JSONObject(NativeBridge.identify(pending.getAbsolutePath()));if(entry.has("error"))throw new IOException(entry.getString("error"));
            String id=entry.getString("title_id");File dir=new File(getFilesDir(),"games/"+id);if(!dir.mkdirs()&&!dir.isDirectory())throw new IOException("Cannot create game storage");
            File game=new File(dir,"game.cxi");Files.move(pending.toPath(),game.toPath(),StandardCopyOption.REPLACE_EXISTING);
            entry.put("game_path",game.getAbsolutePath());JSONArray next=new JSONArray();for(int i=0;i<games.length();i++){JSONObject old=games.getJSONObject(i);if(!old.optString("title_id").equals(id))next.put(old);}next.put(entry);
            File temp=new File(getFilesDir(),"library.json.pending");Files.write(temp.toPath(),next.toString().getBytes(java.nio.charset.StandardCharsets.UTF_8));Files.move(temp.toPath(),libraryFile().toPath(),StandardCopyOption.REPLACE_EXISTING);
            runOnUiThread(()->{games=next;show();});
        }catch(Throwable e){pending.delete();runOnUiThread(()->error(e.getMessage()==null?e.toString():e.getMessage()));}},"Nebby import").start();
    }
}
