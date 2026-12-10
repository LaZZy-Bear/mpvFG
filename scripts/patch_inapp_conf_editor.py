import os, re, shutil, subprocess, sys

REPO       = os.path.expanduser("~/mpvFG-repo")
APK_WORK_W = os.path.expanduser("~/apk_ui_work")
UI_PY      = os.path.join(REPO, "scripts/upgrade_fg_ui.py")

u = open(UI_PY).read()

def must_replace(src, old, new, label):
    if old not in src:
        sys.exit(f"[FAIL] Pattern not found: {label}")
    return src.replace(old, new, 1)

# 1. Implement DialogInterface$OnClickListener
if "Landroid/content/DialogInterface$OnClickListener;" not in u:
    u = must_replace(
        u,
        ".implements Landroid/widget/SeekBar$OnSeekBarChangeListener;",
        ".implements Landroid/widget/SeekBar$OnSeekBarChangeListener;\n.implements Landroid/content/DialogInterface$OnClickListener;",
        "implements"
    )

# 2. Add etConf field
if ".field private etConf:Landroid/widget/EditText;" not in u:
    u = must_replace(
        u,
        ".field private swLog:Landroid/widget/Switch;",
        ".field private swLog:Landroid/widget/Switch;\n.field private etConf:Landroid/widget/EditText;",
        "etConf field"
    )

# 3. Replace openConfExternal() with built-in dark EditText AlertDialog + DialogInterface onClick
new_editor = """.method private openConfExternal()V
    .locals 7
    new-instance v0, Ljava/io/File;
    const-string v1, "/sdcard/mpv/lsfg.conf"
    invoke-direct {{v0, v1}}, Ljava/io/File;-><init>(Ljava/lang/String;)V
    invoke-virtual {{v0}}, Ljava/io/File;->exists()Z
    move-result v1
    if-nez v1, :cond_file_ok
    invoke-direct {{p0}}, Lcom/svp/mpvfg/FgSettingsActivity;->saveConfig()V
    :cond_file_ok

    new-instance v1, Ljava/lang/StringBuilder;
    invoke-direct {{v1}}, Ljava/lang/StringBuilder;-><init>()V
    :try_start_rd
    new-instance v2, Ljava/io/BufferedReader;
    new-instance v3, Ljava/io/FileReader;
    invoke-direct {{v3, v0}}, Ljava/io/FileReader;-><init>(Ljava/io/File;)V
    invoke-direct {{v2, v3}}, Ljava/io/BufferedReader;-><init>(Ljava/io/Reader;)V
    :loop_rd
    invoke-virtual {{v2}}, Ljava/io/BufferedReader;->readLine()Ljava/lang/String;
    move-result-object v3
    if-eqz v3, :done_rd
    invoke-virtual {{v1, v3}}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    const-string v3, "\\n"
    invoke-virtual {{v1, v3}}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    goto :loop_rd
    :done_rd
    invoke-virtual {{v2}}, Ljava/io/BufferedReader;->close()V
    :try_end_rd
    .catch Ljava/lang/Throwable; {{:try_start_rd .. :try_end_rd}} :catch_rd
    :catch_rd

    new-instance v2, Landroid/widget/EditText;
    invoke-direct {{v2, p0}}, Landroid/widget/EditText;-><init>(Landroid/content/Context;)V
    invoke-virtual {{v1}}, Ljava/lang/StringBuilder;->toString()Ljava/lang/String;
    move-result-object v3
    invoke-virtual {{v2, v3}}, Landroid/widget/EditText;->setText(Ljava/lang/CharSequence;)V
    sget-object v3, Landroid/graphics/Typeface;->MONOSPACE:Landroid/graphics/Typeface;
    invoke-virtual {{v2, v3}}, Landroid/widget/EditText;->setTypeface(Landroid/graphics/Typeface;)V
    const/high16 v3, 0x41500000
    invoke-virtual {{v2, v3}}, Landroid/widget/EditText;->setTextSize(F)V
    const v3, {C_LABEL}
    invoke-virtual {{v2, v3}}, Landroid/widget/EditText;->setTextColor(I)V
    const v3, {C_INPUT}
    const v4, {C_INPUT_STR}
    const/16 v5, 0xa
    invoke-direct {{p0, v3, v4, v5}}, Lcom/svp/mpvfg/FgSettingsActivity;->mkBox(III)Landroid/graphics/drawable/GradientDrawable;
    move-result-object v3
    invoke-virtual {{v2, v3}}, Landroid/widget/EditText;->setBackground(Landroid/graphics/drawable/Drawable;)V
    const/16 v3, 0xc
    invoke-direct {{p0, v3}}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v3
    invoke-virtual {{v2, v3, v3, v3, v3}}, Landroid/widget/EditText;->setPadding(IIII)V
    const/4 v3, 0x0
    invoke-virtual {{v2, v3}}, Landroid/widget/EditText;->setSingleLine(Z)V
    const/16 v3, 0xc
    invoke-virtual {{v2, v3}}, Landroid/widget/EditText;->setMinLines(I)V
    const/16 v3, 0x33
    invoke-virtual {{v2, v3}}, Landroid/widget/EditText;->setGravity(I)V
    iput-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->etConf:Landroid/widget/EditText;

    new-instance v3, Landroid/widget/LinearLayout;
    invoke-direct {{v3, p0}}, Landroid/widget/LinearLayout;-><init>(Landroid/content/Context;)V
    const/4 v4, 0x1
    invoke-virtual {{v3, v4}}, Landroid/widget/LinearLayout;->setOrientation(I)V
    const/16 v4, 0x10
    invoke-direct {{p0, v4}}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v4
    const/16 v5, 0x8
    invoke-direct {{p0, v5}}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v5
    invoke-virtual {{v3, v4, v5, v4, v5}}, Landroid/widget/LinearLayout;->setPadding(IIII)V
    new-instance v4, Landroid/widget/LinearLayout$LayoutParams;
    const/4 v5, -0x1
    const/4 v6, -0x2
    invoke-direct {{v4, v5, v6}}, Landroid/widget/LinearLayout$LayoutParams;-><init>(II)V
    invoke-virtual {{v3, v2, v4}}, Landroid/widget/LinearLayout;->addView(Landroid/view/View;Landroid/view/ViewGroup$LayoutParams;)V

    new-instance v4, Landroid/app/AlertDialog$Builder;
    const v5, 0x1030226
    invoke-direct {{v4, p0, v5}}, Landroid/app/AlertDialog$Builder;-><init>(Landroid/content/Context;I)V
    const-string v5, "Edit lsfg.conf"
    invoke-virtual {{v4, v5}}, Landroid/app/AlertDialog$Builder;->setTitle(Ljava/lang/CharSequence;)Landroid/app/AlertDialog$Builder;
    invoke-virtual {{v4, v3}}, Landroid/app/AlertDialog$Builder;->setView(Landroid/view/View;)Landroid/app/AlertDialog$Builder;
    const-string v5, "Save"
    invoke-virtual {{v4, v5, p0}}, Landroid/app/AlertDialog$Builder;->setPositiveButton(Ljava/lang/CharSequence;Landroid/content/DialogInterface$OnClickListener;)Landroid/app/AlertDialog$Builder;
    const-string v5, "Cancel"
    const/4 v6, 0x0
    invoke-virtual {{v4, v5, v6}}, Landroid/app/AlertDialog$Builder;->setNegativeButton(Ljava/lang/CharSequence;Landroid/content/DialogInterface$OnClickListener;)Landroid/app/AlertDialog$Builder;
    invoke-virtual {{v4}}, Landroid/app/AlertDialog$Builder;->show()Landroid/app/AlertDialog;
    return-void
.end method

.method public onClick(Landroid/content/DialogInterface;I)V
    .locals 3
    const/4 v0, -0x1
    if-ne p2, v0, :cond_dlg_done
    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->etConf:Landroid/widget/EditText;
    if-eqz v0, :cond_dlg_done
    invoke-virtual {{v0}}, Landroid/widget/EditText;->getText()Landroid/text/Editable;
    move-result-object v0
    invoke-interface {{v0}}, Ljava/lang/CharSequence;->toString()Ljava/lang/String;
    move-result-object v0

    :try_start_wr
    new-instance v1, Ljava/io/File;
    const-string v2, "/sdcard/mpv"
    invoke-direct {{v1, v2}}, Ljava/io/File;-><init>(Ljava/lang/String;)V
    invoke-virtual {{v1}}, Ljava/io/File;->mkdirs()Z
    new-instance v1, Ljava/io/FileWriter;
    const-string v2, "/sdcard/mpv/lsfg.conf"
    invoke-direct {{v1, v2}}, Ljava/io/FileWriter;-><init>(Ljava/lang/String;)V
    invoke-virtual {{v1, v0}}, Ljava/io/FileWriter;->write(Ljava/lang/String;)V
    invoke-virtual {{v1}}, Ljava/io/FileWriter;->close()V
    invoke-direct {{p0}}, Lcom/svp/mpvfg/FgSettingsActivity;->loadConfig()V
    invoke-direct {{p0}}, Lcom/svp/mpvfg/FgSettingsActivity;->syncViewsFromState()V
    const-string v1, "Saved /sdcard/mpv/lsfg.conf"
    const/4 v2, 0x0
    invoke-static {{p0, v1, v2}}, Landroid/widget/Toast;->makeText(Landroid/content/Context;Ljava/lang/CharSequence;I)Landroid/widget/Toast;
    move-result-object v1
    invoke-virtual {{v1}}, Landroid/widget/Toast;->show()V
    :try_end_wr
    .catch Ljava/lang/Throwable; {{:try_start_wr .. :try_end_wr}} :catch_wr
    return-void
    :catch_wr
    const-string v1, "Failed to save lsfg.conf"
    const/4 v2, 0x1
    invoke-static {{p0, v1, v2}}, Landroid/widget/Toast;->makeText(Landroid/content/Context;Ljava/lang/CharSequence;I)Landroid/widget/Toast;
    move-result-object v1
    invoke-virtual {{v1}}, Landroid/widget/Toast;->show()V
    :cond_dlg_done
    return-void
.end method"""

u_new, count = re.subn(
    r'\.method private openConfExternal\(\)V.*?\.end method',
    new_editor,
    u,
    count=1,
    flags=re.S
)
if count != 1:
    sys.exit("[FAIL] Could not find openConfExternal() in upgrade_fg_ui.py")

open(UI_PY, "w").write(u_new)
print("[OK] Replaced external intent with in-app lsfg.conf editor")

res = subprocess.run([sys.executable, UI_PY], text=True, capture_output=True)
if res.returncode != 0:
    sys.exit(f"[FAIL] upgrade_fg_ui.py\n{res.stdout}\n{res.stderr}")
print(res.stdout.strip())

for root, _, files in os.walk(APK_WORK_W):
    if "FgSettingsActivity.smali" in files:
        shutil.copy2(
            os.path.join(root, "FgSettingsActivity.smali"),
            os.path.join(REPO, "android/smali/com/svp/mpvfg/FgSettingsActivity.smali")
        )
        print("[OK] Synced FgSettingsActivity.smali to repo")
        break
