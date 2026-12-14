.class public Lcom/svp/mpvfg/FgSettingsActivity;
.super Landroid/app/Activity;
.implements Landroid/view/View$OnClickListener;
.implements Landroid/widget/SeekBar$OnSeekBarChangeListener;
.implements Landroid/content/DialogInterface$OnClickListener;

.field private static sHost:Landroid/app/Activity;
.field private static sLastOpen:J

.field private fOn:I
.field private fAlgo:I
.field private fMult:I
.field private fTarget:I
.field private fScale:I
.field private fFsr:I
.field private fSharp:I
.field private fSub:I
.field private fDelay:I
.field private fScan:I
.field private fSad:I
.field private fSmooth:I
.field private fLog:I
.field private fHz:I
.field private fQuality:I

.field private swOn:Landroid/widget/Switch;
.field private spAlgo:Landroid/widget/Spinner;
.field private spQuality:Landroid/widget/Spinner;
.field private spMult:Landroid/widget/Spinner;
.field private spTarget:Landroid/widget/Spinner;
.field private spHz:Landroid/widget/Spinner;
.field private sbScale:Landroid/widget/SeekBar;
.field private tvScale:Landroid/widget/TextView;
.field private swFsr:Landroid/widget/Switch;
.field private sbSharp:Landroid/widget/SeekBar;
.field private tvSharp:Landroid/widget/TextView;
.field private spSub:Landroid/widget/Spinner;
.field private sbDelay:Landroid/widget/SeekBar;
.field private tvDelay:Landroid/widget/TextView;
.field private sbScan:Landroid/widget/SeekBar;
.field private tvScan:Landroid/widget/TextView;
.field private sbSad:Landroid/widget/SeekBar;
.field private tvSad:Landroid/widget/TextView;
.field private sbSmooth:Landroid/widget/SeekBar;
.field private tvSmooth:Landroid/widget/TextView;
.field private swLog:Landroid/widget/Switch;
.field private etConf:Landroid/widget/EditText;

.method public constructor <init>()V
    .locals 0
    invoke-direct {p0}, Landroid/app/Activity;-><init>()V
    return-void
.end method

.method public static setHost(Landroid/app/Activity;)V
    .locals 0
    sput-object p0, Lcom/svp/mpvfg/FgSettingsActivity;->sHost:Landroid/app/Activity;
    return-void
.end method

.method public static openAndPop(Ljava/util/List;)V
    .locals 6
    :try_start_pop
    if-eqz p0, :cond_nopop
    invoke-interface {p0}, Ljava/util/List;->size()I
    move-result v0
    const/4 v1, 0x1
    if-le v0, v1, :cond_nopop
    add-int/lit8 v0, v0, -0x1
    invoke-interface {p0, v0}, Ljava/util/List;->remove(I)Ljava/lang/Object;
    :cond_nopop
    :try_end_pop
    .catch Ljava/lang/Throwable; {:try_start_pop .. :try_end_pop} :catch_pop
    :catch_pop

    invoke-static {}, Ljava/lang/System;->currentTimeMillis()J
    move-result-wide v0
    sget-wide v2, Lcom/svp/mpvfg/FgSettingsActivity;->sLastOpen:J
    sub-long v2, v0, v2
    const-wide/16 v4, 0x1f4
    cmp-long v2, v2, v4
    if-gez v2, :cond_launch
    return-void

    :cond_launch
    sput-wide v0, Lcom/svp/mpvfg/FgSettingsActivity;->sLastOpen:J
    sget-object v0, Lcom/svp/mpvfg/FgSettingsActivity;->sHost:Landroid/app/Activity;
    if-eqz v0, :cond_done
    new-instance v1, Landroid/content/Intent;
    const-class v2, Lcom/svp/mpvfg/FgSettingsActivity;
    invoke-direct {v1, v0, v2}, Landroid/content/Intent;-><init>(Landroid/content/Context;Ljava/lang/Class;)V
    invoke-virtual {v0, v1}, Landroid/app/Activity;->startActivity(Landroid/content/Intent;)V
    :cond_done
    return-void
.end method

.method private dp(I)I
    .locals 2
    invoke-virtual {p0}, Landroid/app/Activity;->getResources()Landroid/content/res/Resources;
    move-result-object v0
    invoke-virtual {v0}, Landroid/content/res/Resources;->getDisplayMetrics()Landroid/util/DisplayMetrics;
    move-result-object v0
    iget v0, v0, Landroid/util/DisplayMetrics;->density:F
    int-to-float v1, p1
    mul-float/2addr v1, v0
    float-to-int v0, v1
    return v0
.end method

.method private mkBox(III)Landroid/graphics/drawable/GradientDrawable;
    .locals 3
    new-instance v0, Landroid/graphics/drawable/GradientDrawable;
    invoke-direct {v0}, Landroid/graphics/drawable/GradientDrawable;-><init>()V
    invoke-virtual {v0, p1}, Landroid/graphics/drawable/GradientDrawable;->setColor(I)V
    invoke-direct {p0, p3}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v1
    int-to-float v1, v1
    invoke-virtual {v0, v1}, Landroid/graphics/drawable/GradientDrawable;->setCornerRadius(F)V
    if-eqz p2, :cond_nostr
    const/4 v2, 0x1
    invoke-direct {p0, v2}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v2
    invoke-virtual {v0, v2, p2}, Landroid/graphics/drawable/GradientDrawable;->setStroke(II)V
    :cond_nostr
    return-object v0
.end method

.method private mkCard(Landroid/widget/LinearLayout;Ljava/lang/String;)Landroid/widget/LinearLayout;
    .locals 6
    new-instance v0, Landroid/widget/LinearLayout;
    invoke-direct {v0, p0}, Landroid/widget/LinearLayout;-><init>(Landroid/content/Context;)V
    const/4 v1, 0x1
    invoke-virtual {v0, v1}, Landroid/widget/LinearLayout;->setOrientation(I)V

    const v2, -0xe7e5de
    const v3, -0xd7d3c6
    const/16 v4, 0x12
    invoke-direct {p0, v2, v3, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->mkBox(III)Landroid/graphics/drawable/GradientDrawable;
    move-result-object v2
    invoke-virtual {v0, v2}, Landroid/widget/LinearLayout;->setBackground(Landroid/graphics/drawable/Drawable;)V

    const/16 v2, 0x10
    invoke-direct {p0, v2}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v2
    const/16 v3, 0xe
    invoke-direct {p0, v3}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v3
    invoke-virtual {v0, v2, v3, v2, v3}, Landroid/widget/LinearLayout;->setPadding(IIII)V

    new-instance v4, Landroid/widget/LinearLayout$LayoutParams;
    const/4 v5, -0x1
    const/4 v1, -0x2
    invoke-direct {v4, v5, v1}, Landroid/widget/LinearLayout$LayoutParams;-><init>(II)V
    const/4 v5, 0x0
    invoke-virtual {v4, v5, v5, v5, v3}, Landroid/widget/LinearLayout$LayoutParams;->setMargins(IIII)V
    invoke-virtual {p1, v0, v4}, Landroid/widget/LinearLayout;->addView(Landroid/view/View;Landroid/view/ViewGroup$LayoutParams;)V

    new-instance v1, Landroid/widget/TextView;
    invoke-direct {v1, p0}, Landroid/widget/TextView;-><init>(Landroid/content/Context;)V
    invoke-virtual {v1, p2}, Landroid/widget/TextView;->setText(Ljava/lang/CharSequence;)V
    const v2, -0x839301
    invoke-virtual {v1, v2}, Landroid/widget/TextView;->setTextColor(I)V
    const/high16 v2, 0x41400000
    invoke-virtual {v1, v2}, Landroid/widget/TextView;->setTextSize(F)V
    sget-object v2, Landroid/graphics/Typeface;->DEFAULT_BOLD:Landroid/graphics/Typeface;
    invoke-virtual {v1, v2}, Landroid/widget/TextView;->setTypeface(Landroid/graphics/Typeface;)V
    const/4 v2, 0x6
    invoke-direct {p0, v2}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v2
    invoke-virtual {v1, v5, v5, v5, v2}, Landroid/widget/TextView;->setPadding(IIII)V
    invoke-virtual {v0, v1}, Landroid/widget/LinearLayout;->addView(Landroid/view/View;)V
    return-object v0
.end method

.method private mkSwitch(Landroid/widget/LinearLayout;Ljava/lang/String;)Landroid/widget/Switch;
    .locals 5
    new-instance v0, Landroid/widget/Switch;
    invoke-direct {v0, p0}, Landroid/widget/Switch;-><init>(Landroid/content/Context;)V
    invoke-virtual {v0, p2}, Landroid/widget/Switch;->setText(Ljava/lang/CharSequence;)V
    const/4 v1, -0x1
    invoke-virtual {v0, v1}, Landroid/widget/Switch;->setTextColor(I)V
    const/high16 v2, 0x41700000
    invoke-virtual {v0, v2}, Landroid/widget/Switch;->setTextSize(F)V
    const/16 v2, 0xa
    invoke-direct {p0, v2}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v2
    const/4 v3, 0x0
    invoke-virtual {v0, v3, v2, v3, v2}, Landroid/widget/Switch;->setPadding(IIII)V

    new-instance v4, Landroid/widget/LinearLayout$LayoutParams;
    const/4 v2, -0x2
    invoke-direct {v4, v1, v2}, Landroid/widget/LinearLayout$LayoutParams;-><init>(II)V
    invoke-virtual {p1, v0, v4}, Landroid/widget/LinearLayout;->addView(Landroid/view/View;Landroid/view/ViewGroup$LayoutParams;)V
    return-object v0
.end method

.method private mkLabel(Landroid/widget/LinearLayout;Ljava/lang/String;)Landroid/widget/TextView;
    .locals 4
    new-instance v0, Landroid/widget/TextView;
    invoke-direct {v0, p0}, Landroid/widget/TextView;-><init>(Landroid/content/Context;)V
    invoke-virtual {v0, p2}, Landroid/widget/TextView;->setText(Ljava/lang/CharSequence;)V
    const v1, -0x1b1910
    invoke-virtual {v0, v1}, Landroid/widget/TextView;->setTextColor(I)V
    const/high16 v1, 0x41600000
    invoke-virtual {v0, v1}, Landroid/widget/TextView;->setTextSize(F)V
    const/16 v1, 0xa
    invoke-direct {p0, v1}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v1
    const/4 v2, 0x4
    invoke-direct {p0, v2}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v2
    const/4 v3, 0x0
    invoke-virtual {v0, v3, v1, v3, v2}, Landroid/widget/TextView;->setPadding(IIII)V
    invoke-virtual {p1, v0}, Landroid/widget/LinearLayout;->addView(Landroid/view/View;)V
    return-object v0
.end method

.method private mkSeek(Landroid/widget/LinearLayout;I)Landroid/widget/SeekBar;
    .locals 4
    new-instance v0, Landroid/widget/SeekBar;
    invoke-direct {v0, p0}, Landroid/widget/SeekBar;-><init>(Landroid/content/Context;)V
    invoke-virtual {v0, p2}, Landroid/widget/SeekBar;->setMax(I)V
    invoke-virtual {v0, p0}, Landroid/widget/SeekBar;->setOnSeekBarChangeListener(Landroid/widget/SeekBar$OnSeekBarChangeListener;)V
    const v1, -0x839301
    invoke-static {v1}, Landroid/content/res/ColorStateList;->valueOf(I)Landroid/content/res/ColorStateList;
    move-result-object v1
    invoke-virtual {v0, v1}, Landroid/widget/SeekBar;->setProgressTintList(Landroid/content/res/ColorStateList;)V
    invoke-virtual {v0, v1}, Landroid/widget/SeekBar;->setThumbTintList(Landroid/content/res/ColorStateList;)V
    const/4 v2, 0x6
    invoke-direct {p0, v2}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v2
    const/4 v3, 0x0
    invoke-virtual {v0, v3, v2, v3, v2}, Landroid/widget/SeekBar;->setPadding(IIII)V
    invoke-virtual {p1, v0}, Landroid/widget/LinearLayout;->addView(Landroid/view/View;)V
    return-object v0
.end method

.method private mkSpinner(Landroid/widget/LinearLayout;Ljava/lang/String;[Ljava/lang/String;)Landroid/widget/Spinner;
    .locals 5
    invoke-direct {p0, p1, p2}, Lcom/svp/mpvfg/FgSettingsActivity;->mkLabel(Landroid/widget/LinearLayout;Ljava/lang/String;)Landroid/widget/TextView;
    new-instance v0, Landroid/widget/Spinner;
    invoke-direct {v0, p0}, Landroid/widget/Spinner;-><init>(Landroid/content/Context;)V
    new-instance v1, Landroid/widget/ArrayAdapter;
    const v2, 0x1090009
    invoke-direct {v1, p0, v2, p3}, Landroid/widget/ArrayAdapter;-><init>(Landroid/content/Context;I[Ljava/lang/Object;)V
    invoke-virtual {v0, v1}, Landroid/widget/Spinner;->setAdapter(Landroid/widget/SpinnerAdapter;)V

    const v2, -0xdddacf
    const v3, -0xcac5b3
    const/16 v4, 0xc
    invoke-direct {p0, v2, v3, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->mkBox(III)Landroid/graphics/drawable/GradientDrawable;
    move-result-object v2
    invoke-virtual {v0, v2}, Landroid/widget/Spinner;->setBackground(Landroid/graphics/drawable/Drawable;)V

    const/16 v2, 0x8
    invoke-direct {p0, v2}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v2
    const/4 v3, 0x2
    invoke-direct {p0, v3}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v3
    invoke-virtual {v0, v2, v3, v2, v3}, Landroid/widget/Spinner;->setPadding(IIII)V

    new-instance v4, Landroid/widget/LinearLayout$LayoutParams;
    const/4 v2, -0x1
    const/4 v3, -0x2
    invoke-direct {v4, v2, v3}, Landroid/widget/LinearLayout$LayoutParams;-><init>(II)V
    const/4 v2, 0x4
    invoke-direct {p0, v2}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v2
    const/4 v3, 0x0
    invoke-virtual {v4, v3, v3, v3, v2}, Landroid/widget/LinearLayout$LayoutParams;->setMargins(IIII)V
    invoke-virtual {p1, v0, v4}, Landroid/widget/LinearLayout;->addView(Landroid/view/View;Landroid/view/ViewGroup$LayoutParams;)V
    return-object v0
.end method

.method private mkBtn(Ljava/lang/String;IIII)Landroid/widget/Button;
    .locals 3
    new-instance v0, Landroid/widget/Button;
    invoke-direct {v0, p0}, Landroid/widget/Button;-><init>(Landroid/content/Context;)V
    invoke-virtual {v0, p2}, Landroid/widget/Button;->setId(I)V
    invoke-virtual {v0, p1}, Landroid/widget/Button;->setText(Ljava/lang/CharSequence;)V
    invoke-virtual {v0, p4}, Landroid/widget/Button;->setTextColor(I)V
    const/4 v1, 0x0
    invoke-virtual {v0, v1}, Landroid/widget/Button;->setAllCaps(Z)V
    const/high16 v1, 0x41700000
    invoke-virtual {v0, v1}, Landroid/widget/Button;->setTextSize(F)V
    sget-object v1, Landroid/graphics/Typeface;->DEFAULT_BOLD:Landroid/graphics/Typeface;
    invoke-virtual {v0, v1}, Landroid/widget/Button;->setTypeface(Landroid/graphics/Typeface;)V
    const/16 v1, 0xe
    invoke-direct {p0, p3, p5, v1}, Lcom/svp/mpvfg/FgSettingsActivity;->mkBox(III)Landroid/graphics/drawable/GradientDrawable;
    move-result-object v1
    invoke-virtual {v0, v1}, Landroid/widget/Button;->setBackground(Landroid/graphics/drawable/Drawable;)V
    const/16 v1, 0x30
    invoke-direct {p0, v1}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v1
    invoke-virtual {v0, v1}, Landroid/widget/Button;->setMinimumHeight(I)V
    invoke-virtual {v0, p0}, Landroid/widget/Button;->setOnClickListener(Landroid/view/View$OnClickListener;)V
    return-object v0
.end method

.method private resetDefaults()V
    .locals 2
    const/4 v0, 0x1
    iput v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fOn:I
    const/4 v0, 0x2
    iput v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fAlgo:I
    iput v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fMult:I
    const/4 v0, 0x0
    iput v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fTarget:I
    const/16 v0, 0x41
    iput v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fScale:I
    const/4 v0, 0x1
    iput v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fFsr:I
    const/16 v0, 0x37
    iput v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fSharp:I
    const/4 v0, 0x1
    iput v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fSub:I
    const/16 v0, 0x50
    iput v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fDelay:I
    const/16 v0, 0xf
    iput v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fScan:I
    const/16 v0, 0x2d
    iput v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fSad:I
    const/16 v0, 0x3c
    iput v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fSmooth:I
    const/4 v0, 0x0
    iput v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fLog:I
    const/16 v0, 0x78
    iput v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fHz:I
    const/4 v0, 0x0
    iput v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fQuality:I
    return-void
.end method

.method private loadConfig()V
    .locals 7
    invoke-direct {p0}, Lcom/svp/mpvfg/FgSettingsActivity;->resetDefaults()V
    :try_start_rd
    new-instance v0, Ljava/io/File;
    const-string v1, "/sdcard/mpv/mpvfg.conf"
    invoke-direct {v0, v1}, Ljava/io/File;-><init>(Ljava/lang/String;)V
    invoke-virtual {v0}, Ljava/io/File;->exists()Z
    move-result v1
    if-nez v1, :cond_open
    return-void

    :cond_open
    new-instance v1, Ljava/io/BufferedReader;
    new-instance v2, Ljava/io/FileReader;
    invoke-direct {v2, v0}, Ljava/io/FileReader;-><init>(Ljava/io/File;)V
    invoke-direct {v1, v2}, Ljava/io/BufferedReader;-><init>(Ljava/io/Reader;)V

    :loop_rd
    invoke-virtual {v1}, Ljava/io/BufferedReader;->readLine()Ljava/lang/String;
    move-result-object v2
    if-eqz v2, :cond_eof
    invoke-virtual {v2}, Ljava/lang/String;->trim()Ljava/lang/String;
    move-result-object v2
    const-string v3, "#"
    invoke-virtual {v2, v3}, Ljava/lang/String;->startsWith(Ljava/lang/String;)Z
    move-result v3
    if-nez v3, :loop_rd
    const/16 v3, 0x3d
    invoke-virtual {v2, v3}, Ljava/lang/String;->indexOf(I)I
    move-result v3
    if-lez v3, :loop_rd

    const/4 v4, 0x0
    invoke-virtual {v2, v4, v3}, Ljava/lang/String;->substring(II)Ljava/lang/String;
    move-result-object v4
    invoke-virtual {v4}, Ljava/lang/String;->trim()Ljava/lang/String;
    move-result-object v4
    add-int/lit8 v3, v3, 0x1
    invoke-virtual {v2, v3}, Ljava/lang/String;->substring(I)Ljava/lang/String;
    move-result-object v5
    invoke-virtual {v5}, Ljava/lang/String;->trim()Ljava/lang/String;
    move-result-object v5

    const-string v6, "algo"
    invoke-virtual {v4, v6}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v6
    if-eqz v6, :cond_not_algo
    const-string v6, "anime"
    invoke-virtual {v5, v6}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v6
    if-eqz v6, :cond_a1
    const/4 v6, 0x0
    iput v6, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fAlgo:I
    goto :loop_rd
    :cond_a1
    const-string v6, "movie"
    invoke-virtual {v5, v6}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v6
    if-eqz v6, :cond_a2
    const/4 v6, 0x1
    iput v6, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fAlgo:I
    goto :loop_rd
    :cond_a2
    const/4 v6, 0x2
    iput v6, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fAlgo:I
    goto :loop_rd

    :cond_not_algo
    :try_start_num
    invoke-static {v5}, Ljava/lang/Integer;->parseInt(Ljava/lang/String;)I
    move-result v5
    :try_end_num
    .catch Ljava/lang/Throwable; {:try_start_num .. :try_end_num} :loop_rd

    const-string v6, "on"
    invoke-virtual {v4, v6}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v6
    if-eqz v6, :cond_k1
    iput v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fOn:I
    goto :loop_rd

    :cond_k1
    const-string v6, "mult"
    invoke-virtual {v4, v6}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v6
    if-eqz v6, :cond_k2
    iput v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fMult:I
    goto :loop_rd

    :cond_k2
    const-string v6, "target"
    invoke-virtual {v4, v6}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v6
    if-eqz v6, :cond_k3
    iput v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fTarget:I
    goto :loop_rd

    :cond_k3
    const-string v6, "scale"
    invoke-virtual {v4, v6}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v6
    if-eqz v6, :cond_k4
    iput v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fScale:I
    goto :loop_rd

    :cond_k4
    const-string v6, "fsr"
    invoke-virtual {v4, v6}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v6
    if-eqz v6, :cond_k5
    iput v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fFsr:I
    goto :loop_rd

    :cond_k5
    const-string v6, "sharp"
    invoke-virtual {v4, v6}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v6
    if-eqz v6, :cond_k6
    iput v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fSharp:I
    goto :loop_rd

    :cond_k6
    const-string v6, "sub_shield"
    invoke-virtual {v4, v6}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v6
    if-eqz v6, :cond_k7
    iput v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fSub:I
    goto :loop_rd

    :cond_k7
    const-string v6, "auto_delay"
    invoke-virtual {v4, v6}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v6
    if-eqz v6, :cond_k8
    iput v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fDelay:I
    goto :loop_rd

    :cond_k8
    const-string v6, "auto_scan"
    invoke-virtual {v4, v6}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v6
    if-eqz v6, :cond_k9
    iput v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fScan:I
    goto :loop_rd

    :cond_k9
    const-string v6, "sad_cut"
    invoke-virtual {v4, v6}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v6
    if-eqz v6, :cond_k10
    iput v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fSad:I
    goto :loop_rd

    :cond_k10
    const-string v6, "smooth"
    invoke-virtual {v4, v6}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v6
    if-eqz v6, :cond_k11
    iput v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fSmooth:I
    goto :loop_rd

    :cond_k11
    const-string v6, "log"
    invoke-virtual {v4, v6}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v6
    if-eqz v6, :cond_k12
    iput v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fLog:I
    goto :loop_rd

    :cond_k12
    const-string v6, "hz"
    invoke-virtual {v4, v6}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v6
    if-eqz v6, :cond_k13
    iput v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fHz:I
    goto :loop_rd

    :cond_k13
    const-string v6, "quality"
    invoke-virtual {v4, v6}, Ljava/lang/String;->equals(Ljava/lang/Object;)Z
    move-result v6
    if-eqz v6, :loop_rd
    iput v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fQuality:I
    goto :loop_rd

    :cond_eof
    invoke-virtual {v1}, Ljava/io/BufferedReader;->close()V
    :try_end_rd
    .catch Ljava/lang/Throwable; {:try_start_rd .. :try_end_rd} :catch_rd
    :catch_rd
    return-void
.end method

.method private saveConfig()V
    .locals 5
    :try_start_wr
    new-instance v0, Ljava/io/File;
    const-string v1, "/sdcard/mpv"
    invoke-direct {v0, v1}, Ljava/io/File;-><init>(Ljava/lang/String;)V
    invoke-virtual {v0}, Ljava/io/File;->mkdirs()Z

    new-instance v1, Ljava/lang/StringBuilder;
    invoke-direct {v1}, Ljava/lang/StringBuilder;-><init>()V

    const-string v2, "on="
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->swOn:Landroid/widget/Switch;
    invoke-virtual {v2}, Landroid/widget/Switch;->isChecked()Z
    move-result v2
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v2, "\n"
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;

    const-string v2, "algo="
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->spAlgo:Landroid/widget/Spinner;
    invoke-virtual {v2}, Landroid/widget/Spinner;->getSelectedItemPosition()I
    move-result v2
    if-nez v2, :cond_al1
    const-string v3, "auto"
    goto :cond_al_end
    :cond_al1
    const/4 v3, 0x1
    if-ne v2, v3, :cond_al2
    const-string v3, "anime"
    goto :cond_al_end
    :cond_al2
    const-string v3, "movie"
    :cond_al_end
    invoke-virtual {v1, v3}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    const-string v2, "\n"
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;

    const-string v2, "quality="
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->spQuality:Landroid/widget/Spinner;
    invoke-virtual {v2}, Landroid/widget/Spinner;->getSelectedItemPosition()I
    move-result v2
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v2, "\n"
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;

    const-string v2, "mult="
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->spMult:Landroid/widget/Spinner;
    invoke-virtual {v2}, Landroid/widget/Spinner;->getSelectedItemPosition()I
    move-result v2
    add-int/lit8 v2, v2, 0x2
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v2, "\n"
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;

    const-string v2, "target="
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->spTarget:Landroid/widget/Spinner;
    invoke-virtual {v2}, Landroid/widget/Spinner;->getSelectedItemPosition()I
    move-result v2
    if-nez v2, :cond_tg1
    const/4 v3, 0x0
    goto :cond_tg_end
    :cond_tg1
    const/4 v3, 0x1
    if-ne v2, v3, :cond_tg2
    const/16 v3, 0x3c
    goto :cond_tg_end
    :cond_tg2
    const/4 v3, 0x2
    if-ne v2, v3, :cond_tg3
    const/16 v3, 0x5a
    goto :cond_tg_end
    :cond_tg3
    const/16 v3, 0x78
    :cond_tg_end
    invoke-virtual {v1, v3}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v2, "\n"
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;

    const-string v2, "hz="
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->spHz:Landroid/widget/Spinner;
    invoke-virtual {v2}, Landroid/widget/Spinner;->getSelectedItemPosition()I
    move-result v2
    if-nez v2, :cond_hz1
    const/16 v3, 0x3c
    goto :cond_hz_end
    :cond_hz1
    const/4 v3, 0x1
    if-ne v2, v3, :cond_hz2
    const/16 v3, 0x5a
    goto :cond_hz_end
    :cond_hz2
    const/4 v3, 0x2
    if-ne v2, v3, :cond_hz3
    const/16 v3, 0x78
    goto :cond_hz_end
    :cond_hz3
    const/16 v3, 0x90
    :cond_hz_end
    invoke-virtual {v1, v3}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v2, "\n"
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;

    const-string v2, "scale="
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbScale:Landroid/widget/SeekBar;
    invoke-virtual {v2}, Landroid/widget/SeekBar;->getProgress()I
    move-result v2
    add-int/lit8 v2, v2, 0x23
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v2, "\n"
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;

    const-string v2, "fsr="
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->swFsr:Landroid/widget/Switch;
    invoke-virtual {v2}, Landroid/widget/Switch;->isChecked()Z
    move-result v2
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v2, "\n"
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;

    const-string v2, "sharp="
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbSharp:Landroid/widget/SeekBar;
    invoke-virtual {v2}, Landroid/widget/SeekBar;->getProgress()I
    move-result v2
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v2, "\n"
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;

    const-string v2, "sub_shield="
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->spSub:Landroid/widget/Spinner;
    invoke-virtual {v2}, Landroid/widget/Spinner;->getSelectedItemPosition()I
    move-result v2
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v2, "\n"
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;

    const-string v2, "auto_delay="
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbDelay:Landroid/widget/SeekBar;
    invoke-virtual {v2}, Landroid/widget/SeekBar;->getProgress()I
    move-result v2
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v2, "\n"
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;

    const-string v2, "auto_scan="
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbScan:Landroid/widget/SeekBar;
    invoke-virtual {v2}, Landroid/widget/SeekBar;->getProgress()I
    move-result v2
    add-int/lit8 v2, v2, 0x5
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v2, "\n"
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;

    const-string v2, "sad_cut="
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbSad:Landroid/widget/SeekBar;
    invoke-virtual {v2}, Landroid/widget/SeekBar;->getProgress()I
    move-result v2
    add-int/lit8 v2, v2, 0xf
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v2, "\n"
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;

    const-string v2, "smooth="
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbSmooth:Landroid/widget/SeekBar;
    invoke-virtual {v2}, Landroid/widget/SeekBar;->getProgress()I
    move-result v2
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v2, "\n"
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;

    const-string v2, "log="
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->swLog:Landroid/widget/Switch;
    invoke-virtual {v2}, Landroid/widget/Switch;->isChecked()Z
    move-result v2
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v2, "\n"
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;

    new-instance v2, Ljava/io/FileWriter;
    const-string v3, "/sdcard/mpv/mpvfg.conf"
    const/4 v4, 0x0
    invoke-direct {v2, v3, v4}, Ljava/io/FileWriter;-><init>(Ljava/lang/String;Z)V
    invoke-virtual {v1}, Ljava/lang/StringBuilder;->toString()Ljava/lang/String;
    move-result-object v3
    invoke-virtual {v2, v3}, Ljava/io/FileWriter;->write(Ljava/lang/String;)V
    invoke-virtual {v2}, Ljava/io/FileWriter;->close()V

    iget-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->swOn:Landroid/widget/Switch;
    invoke-virtual {v2}, Landroid/widget/Switch;->isChecked()Z
    move-result v2
    invoke-direct {p0, v2}, Lcom/svp/mpvfg/FgSettingsActivity;->writeMpvProfile(Z)V

    const-string v2, "Profile saved (reopen video for 10-bit/MEMC switch)"
    const/4 v3, 0x0
    invoke-static {p0, v2, v3}, Landroid/widget/Toast;->makeText(Landroid/content/Context;Ljava/lang/CharSequence;I)Landroid/widget/Toast;
    move-result-object v2
    invoke-virtual {v2}, Landroid/widget/Toast;->show()V
    invoke-virtual {p0}, Landroid/app/Activity;->finish()V
    return-void
    :try_end_wr
    .catch Ljava/lang/Throwable; {:try_start_wr .. :try_end_wr} :catch_wr

    :catch_wr
    move-exception v0
    new-instance v1, Ljava/lang/StringBuilder;
    invoke-direct {v1}, Ljava/lang/StringBuilder;-><init>()V
    const-string v2, "Save failed (grant All Files Access): "
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    invoke-virtual {v0}, Ljava/lang/Throwable;->getMessage()Ljava/lang/String;
    move-result-object v2
    invoke-virtual {v1, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    invoke-virtual {v1}, Ljava/lang/StringBuilder;->toString()Ljava/lang/String;
    move-result-object v1
    const/4 v2, 0x1
    invoke-static {p0, v1, v2}, Landroid/widget/Toast;->makeText(Landroid/content/Context;Ljava/lang/CharSequence;I)Landroid/widget/Toast;
    move-result-object v1
    invoke-virtual {v1}, Landroid/widget/Toast;->show()V
    return-void
.end method

.method private syncViewsFromState()V
    .locals 4
    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->swOn:Landroid/widget/Switch;
    iget v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fOn:I
    const/4 v2, 0x0
    if-eqz v1, :cond_on0
    const/4 v2, 0x1
    :cond_on0
    invoke-virtual {v0, v2}, Landroid/widget/Switch;->setChecked(Z)V

    iget v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fAlgo:I
    const/4 v2, 0x0
    if-nez v1, :cond_sa1
    const/4 v2, 0x1
    goto :cond_sa_set
    :cond_sa1
    const/4 v0, 0x1
    if-ne v1, v0, :cond_sa_set
    const/4 v2, 0x2
    :cond_sa_set
    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->spAlgo:Landroid/widget/Spinner;
    invoke-virtual {v0, v2}, Landroid/widget/Spinner;->setSelection(I)V
    iget v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fQuality:I
    const/4 v2, 0x0
    if-eqz v1, :cond_sq0
    const/4 v2, 0x1
    :cond_sq0
    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->spQuality:Landroid/widget/Spinner;
    invoke-virtual {v0, v2}, Landroid/widget/Spinner;->setSelection(I)V

    iget v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fMult:I
    add-int/lit8 v2, v1, -0x2
    if-gez v2, :cond_sm_hi
    const/4 v2, 0x0
    :cond_sm_hi
    const/4 v0, 0x3
    if-le v2, v0, :cond_sm_set
    const/4 v2, 0x3
    :cond_sm_set
    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->spMult:Landroid/widget/Spinner;
    invoke-virtual {v0, v2}, Landroid/widget/Spinner;->setSelection(I)V

    iget v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fTarget:I
    if-gtz v1, :cond_st1
    const/4 v2, 0x0
    goto :cond_st_set
    :cond_st1
    const/16 v3, 0x3c
    if-gt v1, v3, :cond_st2
    const/4 v2, 0x1
    goto :cond_st_set
    :cond_st2
    const/16 v3, 0x5a
    if-gt v1, v3, :cond_st3
    const/4 v2, 0x2
    goto :cond_st_set
    :cond_st3
    const/4 v2, 0x3
    :cond_st_set
    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->spTarget:Landroid/widget/Spinner;
    invoke-virtual {v0, v2}, Landroid/widget/Spinner;->setSelection(I)V

    iget v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fHz:I
    const/16 v3, 0x3c
    if-gt v1, v3, :cond_shz1
    const/4 v2, 0x0
    goto :cond_shz_set
    :cond_shz1
    const/16 v3, 0x5a
    if-gt v1, v3, :cond_shz2
    const/4 v2, 0x1
    goto :cond_shz_set
    :cond_shz2
    const/16 v3, 0x78
    if-gt v1, v3, :cond_shz3
    const/4 v2, 0x2
    goto :cond_shz_set
    :cond_shz3
    const/4 v2, 0x3
    :cond_shz_set
    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->spHz:Landroid/widget/Spinner;
    invoke-virtual {v0, v2}, Landroid/widget/Spinner;->setSelection(I)V

    iget v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fScale:I
    add-int/lit8 v1, v1, -0x23
    if-gez v1, :cond_sc1
    const/4 v1, 0x0
    :cond_sc1
    const/16 v2, 0x2d
    if-le v1, v2, :cond_sc2
    const/16 v1, 0x2d
    :cond_sc2
    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbScale:Landroid/widget/SeekBar;
    invoke-virtual {v0, v1}, Landroid/widget/SeekBar;->setProgress(I)V

    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->swFsr:Landroid/widget/Switch;
    iget v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fFsr:I
    const/4 v2, 0x0
    if-eqz v1, :cond_fsr0
    const/4 v2, 0x1
    :cond_fsr0
    invoke-virtual {v0, v2}, Landroid/widget/Switch;->setChecked(Z)V

    iget v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fSharp:I
    if-gez v1, :cond_sh1
    const/4 v1, 0x0
    :cond_sh1
    const/16 v2, 0x64
    if-le v1, v2, :cond_sh2
    const/16 v1, 0x64
    :cond_sh2
    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbSharp:Landroid/widget/SeekBar;
    invoke-virtual {v0, v1}, Landroid/widget/SeekBar;->setProgress(I)V

    iget v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fSub:I
    if-gez v2, :cond_sub_hi
    const/4 v2, 0x0
    :cond_sub_hi
    const/4 v0, 0x2
    if-le v2, v0, :cond_sub_set
    const/4 v2, 0x2
    :cond_sub_set
    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->spSub:Landroid/widget/Spinner;
    invoke-virtual {v0, v2}, Landroid/widget/Spinner;->setSelection(I)V

    iget v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fDelay:I
    if-gez v1, :cond_dl1
    const/4 v1, 0x0
    :cond_dl1
    const/16 v2, 0xb4
    if-le v1, v2, :cond_dl2
    const/16 v1, 0xb4
    :cond_dl2
    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbDelay:Landroid/widget/SeekBar;
    invoke-virtual {v0, v1}, Landroid/widget/SeekBar;->setProgress(I)V

    iget v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fScan:I
    add-int/lit8 v1, v1, -0x5
    if-gez v1, :cond_sn1
    const/4 v1, 0x0
    :cond_sn1
    const/16 v2, 0x28
    if-le v1, v2, :cond_sn2
    const/16 v1, 0x28
    :cond_sn2
    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbScan:Landroid/widget/SeekBar;
    invoke-virtual {v0, v1}, Landroid/widget/SeekBar;->setProgress(I)V

    iget v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fSad:I
    add-int/lit8 v1, v1, -0xf
    if-gez v1, :cond_sd1
    const/4 v1, 0x0
    :cond_sd1
    const/16 v2, 0x46
    if-le v1, v2, :cond_sd2
    const/16 v1, 0x46
    :cond_sd2
    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbSad:Landroid/widget/SeekBar;
    invoke-virtual {v0, v1}, Landroid/widget/SeekBar;->setProgress(I)V

    iget v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fSmooth:I
    if-gez v1, :cond_sm1
    const/4 v1, 0x0
    :cond_sm1
    const/16 v2, 0x64
    if-le v1, v2, :cond_sm2
    const/16 v1, 0x64
    :cond_sm2
    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbSmooth:Landroid/widget/SeekBar;
    invoke-virtual {v0, v1}, Landroid/widget/SeekBar;->setProgress(I)V

    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->swLog:Landroid/widget/Switch;
    iget v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->fLog:I
    const/4 v2, 0x0
    if-eqz v1, :cond_lg0
    const/4 v2, 0x1
    :cond_lg0
    invoke-virtual {v0, v2}, Landroid/widget/Switch;->setChecked(Z)V

    invoke-direct {p0}, Lcom/svp/mpvfg/FgSettingsActivity;->updateLabels()V
    return-void
.end method

.method private updateLabels()V
    .locals 3
    new-instance v0, Ljava/lang/StringBuilder;
    invoke-direct {v0}, Ljava/lang/StringBuilder;-><init>()V
    const-string v1, "Resolution Scale: "
    invoke-virtual {v0, v1}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbScale:Landroid/widget/SeekBar;
    invoke-virtual {v1}, Landroid/widget/SeekBar;->getProgress()I
    move-result v1
    add-int/lit8 v1, v1, 0x23
    invoke-virtual {v0, v1}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v1, "%"
    invoke-virtual {v0, v1}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->tvScale:Landroid/widget/TextView;
    invoke-virtual {v0}, Ljava/lang/StringBuilder;->toString()Ljava/lang/String;
    move-result-object v2
    invoke-virtual {v1, v2}, Landroid/widget/TextView;->setText(Ljava/lang/CharSequence;)V

    new-instance v0, Ljava/lang/StringBuilder;
    invoke-direct {v0}, Ljava/lang/StringBuilder;-><init>()V
    const-string v1, "FSR Sharpness: "
    invoke-virtual {v0, v1}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbSharp:Landroid/widget/SeekBar;
    invoke-virtual {v1}, Landroid/widget/SeekBar;->getProgress()I
    move-result v1
    invoke-virtual {v0, v1}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v1, "%"
    invoke-virtual {v0, v1}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->tvSharp:Landroid/widget/TextView;
    invoke-virtual {v0}, Ljava/lang/StringBuilder;->toString()Ljava/lang/String;
    move-result-object v2
    invoke-virtual {v1, v2}, Landroid/widget/TextView;->setText(Ljava/lang/CharSequence;)V

    new-instance v0, Ljava/lang/StringBuilder;
    invoke-direct {v0}, Ljava/lang/StringBuilder;-><init>()V
    const-string v1, "Auto-Detect Intro Delay: "
    invoke-virtual {v0, v1}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbDelay:Landroid/widget/SeekBar;
    invoke-virtual {v1}, Landroid/widget/SeekBar;->getProgress()I
    move-result v1
    invoke-virtual {v0, v1}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v1, "s"
    invoke-virtual {v0, v1}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->tvDelay:Landroid/widget/TextView;
    invoke-virtual {v0}, Ljava/lang/StringBuilder;->toString()Ljava/lang/String;
    move-result-object v2
    invoke-virtual {v1, v2}, Landroid/widget/TextView;->setText(Ljava/lang/CharSequence;)V

    new-instance v0, Ljava/lang/StringBuilder;
    invoke-direct {v0}, Ljava/lang/StringBuilder;-><init>()V
    const-string v1, "Auto-Detect Scan Window: "
    invoke-virtual {v0, v1}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbScan:Landroid/widget/SeekBar;
    invoke-virtual {v1}, Landroid/widget/SeekBar;->getProgress()I
    move-result v1
    add-int/lit8 v1, v1, 0x5
    invoke-virtual {v0, v1}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v1, "s"
    invoke-virtual {v0, v1}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->tvScan:Landroid/widget/TextView;
    invoke-virtual {v0}, Ljava/lang/StringBuilder;->toString()Ljava/lang/String;
    move-result-object v2
    invoke-virtual {v1, v2}, Landroid/widget/TextView;->setText(Ljava/lang/CharSequence;)V

    new-instance v0, Ljava/lang/StringBuilder;
    invoke-direct {v0}, Ljava/lang/StringBuilder;-><init>()V
    const-string v1, "Scene Cut Threshold (sad_cut): "
    invoke-virtual {v0, v1}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbSad:Landroid/widget/SeekBar;
    invoke-virtual {v1}, Landroid/widget/SeekBar;->getProgress()I
    move-result v1
    add-int/lit8 v1, v1, 0xf
    invoke-virtual {v0, v1}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    iget-object v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->tvSad:Landroid/widget/TextView;
    invoke-virtual {v0}, Ljava/lang/StringBuilder;->toString()Ljava/lang/String;
    move-result-object v2
    invoke-virtual {v1, v2}, Landroid/widget/TextView;->setText(Ljava/lang/CharSequence;)V

    new-instance v0, Ljava/lang/StringBuilder;
    invoke-direct {v0}, Ljava/lang/StringBuilder;-><init>()V
    const-string v1, "Motion Smoothing (smooth): "
    invoke-virtual {v0, v1}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    iget-object v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbSmooth:Landroid/widget/SeekBar;
    invoke-virtual {v1}, Landroid/widget/SeekBar;->getProgress()I
    move-result v1
    invoke-virtual {v0, v1}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    iget-object v1, p0, Lcom/svp/mpvfg/FgSettingsActivity;->tvSmooth:Landroid/widget/TextView;
    invoke-virtual {v0}, Ljava/lang/StringBuilder;->toString()Ljava/lang/String;
    move-result-object v2
    invoke-virtual {v1, v2}, Landroid/widget/TextView;->setText(Ljava/lang/CharSequence;)V
    return-void
.end method

.method protected onCreate(Landroid/os/Bundle;)V
    .locals 9
    invoke-super {p0, p1}, Landroid/app/Activity;->onCreate(Landroid/os/Bundle;)V
    invoke-direct {p0}, Lcom/svp/mpvfg/FgSettingsActivity;->loadConfig()V

    const v2, -0xf1f0ec
    invoke-virtual {p0}, Landroid/app/Activity;->getWindow()Landroid/view/Window;
    move-result-object v0
    invoke-virtual {v0, v2}, Landroid/view/Window;->setStatusBarColor(I)V
    invoke-virtual {v0, v2}, Landroid/view/Window;->setNavigationBarColor(I)V

    new-instance v0, Landroid/widget/ScrollView;
    invoke-direct {v0, p0}, Landroid/widget/ScrollView;-><init>(Landroid/content/Context;)V
    invoke-virtual {v0, v2}, Landroid/widget/ScrollView;->setBackgroundColor(I)V

    new-instance v1, Landroid/widget/LinearLayout;
    invoke-direct {v1, p0}, Landroid/widget/LinearLayout;-><init>(Landroid/content/Context;)V
    const/4 v3, 0x1
    invoke-virtual {v1, v3}, Landroid/widget/LinearLayout;->setOrientation(I)V
    const/16 v3, 0x10
    invoke-direct {p0, v3}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v3
    const/16 v4, 0x26
    invoke-direct {p0, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v4
    invoke-virtual {v1, v3, v4, v3, v4}, Landroid/widget/LinearLayout;->setPadding(IIII)V
    invoke-virtual {v0, v1}, Landroid/widget/ScrollView;->addView(Landroid/view/View;)V

    # Header
    new-instance v4, Landroid/widget/TextView;
    invoke-direct {v4, p0}, Landroid/widget/TextView;-><init>(Landroid/content/Context;)V
    const-string v5, "Frame Generation"
    invoke-virtual {v4, v5}, Landroid/widget/TextView;->setText(Ljava/lang/CharSequence;)V
    const/4 v5, -0x1
    invoke-virtual {v4, v5}, Landroid/widget/TextView;->setTextColor(I)V
    const/high16 v5, 0x41d00000
    invoke-virtual {v4, v5}, Landroid/widget/TextView;->setTextSize(F)V
    sget-object v5, Landroid/graphics/Typeface;->DEFAULT_BOLD:Landroid/graphics/Typeface;
    invoke-virtual {v4, v5}, Landroid/widget/TextView;->setTypeface(Landroid/graphics/Typeface;)V
    invoke-virtual {v1, v4}, Landroid/widget/LinearLayout;->addView(Landroid/view/View;)V

    new-instance v4, Landroid/widget/TextView;
    invoke-direct {v4, p0}, Landroid/widget/TextView;-><init>(Landroid/content/Context;)V
    const-string v5, "MEMC-Vulkan GPU MEMC  \u2022  Live Config"
    invoke-virtual {v4, v5}, Landroid/widget/TextView;->setText(Ljava/lang/CharSequence;)V
    const v5, -0x65614e
    invoke-virtual {v4, v5}, Landroid/widget/TextView;->setTextColor(I)V
    const/high16 v5, 0x41500000
    invoke-virtual {v4, v5}, Landroid/widget/TextView;->setTextSize(F)V
    const/16 v5, 0x10
    invoke-direct {p0, v5}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v5
    const/4 v6, 0x0
    invoke-virtual {v4, v6, v6, v6, v5}, Landroid/widget/TextView;->setPadding(IIII)V
    invoke-virtual {v1, v4}, Landroid/widget/LinearLayout;->addView(Landroid/view/View;)V

    # CARD 1: GENERAL
    # PROFILE SWITCHER CARD
    const-string v3, "PLAYBACK PROFILE (1-TAP SWITCH)"
    invoke-direct {p0, v1, v3}, Lcom/svp/mpvfg/FgSettingsActivity;->mkCard(Landroid/widget/LinearLayout;Ljava/lang/String;)Landroid/widget/LinearLayout;
    move-result-object v2

    new-instance v8, Landroid/widget/LinearLayout;
    invoke-direct {v8, p0}, Landroid/widget/LinearLayout;-><init>(Landroid/content/Context;)V
    const/4 v3, 0x0
    invoke-virtual {v8, v3}, Landroid/widget/LinearLayout;->setOrientation(I)V
    new-instance v3, Landroid/widget/LinearLayout$LayoutParams;
    const/4 v4, -0x1
    const/4 v5, -0x2
    invoke-direct {v3, v4, v5}, Landroid/widget/LinearLayout$LayoutParams;-><init>(II)V
    invoke-virtual {v2, v8, v3}, Landroid/widget/LinearLayout;->addView(Landroid/view/View;Landroid/view/ViewGroup$LayoutParams;)V

    const-string v3, "Frame Gen (8-bit)"
    const/16 v4, 0x69
    const v5, -0x93a319
    const v6, -0x1
    const/4 v7, 0x0
    move-object v2, p0
    invoke-direct/range {v2 .. v7}, Lcom/svp/mpvfg/FgSettingsActivity;->mkBtn(Ljava/lang/String;IIII)Landroid/widget/Button;
    move-result-object v3
    new-instance v4, Landroid/widget/LinearLayout$LayoutParams;
    const/4 v5, 0x0
    const/4 v6, -0x2
    const/high16 v7, 0x3f800000
    invoke-direct {v4, v5, v6, v7}, Landroid/widget/LinearLayout$LayoutParams;-><init>(IIF)V
    const/4 v5, 0x5
    invoke-direct {p0, v5}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v5
    const/4 v6, 0x0
    invoke-virtual {v4, v6, v6, v5, v6}, Landroid/widget/LinearLayout$LayoutParams;->setMargins(IIII)V
    invoke-virtual {v8, v3, v4}, Landroid/widget/LinearLayout;->addView(Landroid/view/View;Landroid/view/ViewGroup$LayoutParams;)V

    const-string v3, "True 10-bit (Cinema)"
    const/16 v4, 0x6a
    const v5, -0xdcdfc3
    const v6, -0x4c5701
    const v7, -0x839301
    move-object v2, p0
    invoke-direct/range {v2 .. v7}, Lcom/svp/mpvfg/FgSettingsActivity;->mkBtn(Ljava/lang/String;IIII)Landroid/widget/Button;
    move-result-object v3
    new-instance v4, Landroid/widget/LinearLayout$LayoutParams;
    const/4 v5, 0x0
    const/4 v6, -0x2
    const/high16 v7, 0x3f800000
    invoke-direct {v4, v5, v6, v7}, Landroid/widget/LinearLayout$LayoutParams;-><init>(IIF)V
    const/4 v5, 0x5
    invoke-direct {p0, v5}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v5
    const/4 v6, 0x0
    invoke-virtual {v4, v5, v6, v6, v6}, Landroid/widget/LinearLayout$LayoutParams;->setMargins(IIII)V
    invoke-virtual {v8, v3, v4}, Landroid/widget/LinearLayout;->addView(Landroid/view/View;Landroid/view/ViewGroup$LayoutParams;)V

    const-string v3, "GENERAL"
    invoke-direct {p0, v1, v3}, Lcom/svp/mpvfg/FgSettingsActivity;->mkCard(Landroid/widget/LinearLayout;Ljava/lang/String;)Landroid/widget/LinearLayout;
    move-result-object v2

    const-string v4, "Enable Frame Generation"
    invoke-direct {p0, v2, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->mkSwitch(Landroid/widget/LinearLayout;Ljava/lang/String;)Landroid/widget/Switch;
    move-result-object v4
    iput-object v4, p0, Lcom/svp/mpvfg/FgSettingsActivity;->swOn:Landroid/widget/Switch;

    const/4 v4, 0x3
    new-array v5, v4, [Ljava/lang/String;
    const/4 v6, 0x0
    const-string v7, "Auto (Smart Lock)"
    aput-object v7, v5, v6
    const/4 v6, 0x1
    const-string v7, "Anime (2D Sharp)"
    aput-object v7, v5, v6
    const/4 v6, 0x2
    const-string v7, "Movie (Occlusion Mask)"
    aput-object v7, v5, v6
    const-string v6, "Detection Mode"
    invoke-direct {p0, v2, v6, v5}, Lcom/svp/mpvfg/FgSettingsActivity;->mkSpinner(Landroid/widget/LinearLayout;Ljava/lang/String;[Ljava/lang/String;)Landroid/widget/Spinner;
    move-result-object v5
    iput-object v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->spAlgo:Landroid/widget/Spinner;

    const/4 v4, 0x2
    new-array v5, v4, [Ljava/lang/String;
    const/4 v6, 0x0
    const-string v7, "Eco (L2 + 5-Tap L0)"
    aput-object v7, v5, v6
    const/4 v6, 0x1
    const-string v7, "Ultra (True L1 100%)"
    aput-object v7, v5, v6
    const-string v6, "MEMC Quality"
    invoke-direct {p0, v2, v6, v5}, Lcom/svp/mpvfg/FgSettingsActivity;->mkSpinner(Landroid/widget/LinearLayout;Ljava/lang/String;[Ljava/lang/String;)Landroid/widget/Spinner;
    move-result-object v5
    iput-object v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->spQuality:Landroid/widget/Spinner;

    const/4 v4, 0x4
    new-array v5, v4, [Ljava/lang/String;
    const/4 v6, 0x0
    const-string v7, "2x"
    aput-object v7, v5, v6
    const/4 v6, 0x1
    const-string v7, "3x"
    aput-object v7, v5, v6
    const/4 v6, 0x2
    const-string v7, "4x"
    aput-object v7, v5, v6
    const/4 v6, 0x3
    const-string v7, "5x"
    aput-object v7, v5, v6
    const-string v6, "Frame Rate Multiplier (mult)"
    invoke-direct {p0, v2, v6, v5}, Lcom/svp/mpvfg/FgSettingsActivity;->mkSpinner(Landroid/widget/LinearLayout;Ljava/lang/String;[Ljava/lang/String;)Landroid/widget/Spinner;
    move-result-object v5
    iput-object v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->spMult:Landroid/widget/Spinner;

    const/4 v4, 0x4
    new-array v5, v4, [Ljava/lang/String;
    const/4 v6, 0x0
    const-string v7, "Off (Use Multiplier)"
    aput-object v7, v5, v6
    const/4 v6, 0x1
    const-string v7, "60 fps"
    aput-object v7, v5, v6
    const/4 v6, 0x2
    const-string v7, "90 fps"
    aput-object v7, v5, v6
    const/4 v6, 0x3
    const-string v7, "120 fps"
    aput-object v7, v5, v6
    const-string v6, "Target FPS (target)"
    invoke-direct {p0, v2, v6, v5}, Lcom/svp/mpvfg/FgSettingsActivity;->mkSpinner(Landroid/widget/LinearLayout;Ljava/lang/String;[Ljava/lang/String;)Landroid/widget/Spinner;
    move-result-object v5
    iput-object v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->spTarget:Landroid/widget/Spinner;

    const/4 v4, 0x4
    new-array v5, v4, [Ljava/lang/String;
    const/4 v6, 0x0
    const-string v7, "60 Hz"
    aput-object v7, v5, v6
    const/4 v6, 0x1
    const-string v7, "90 Hz"
    aput-object v7, v5, v6
    const/4 v6, 0x2
    const-string v7, "120 Hz"
    aput-object v7, v5, v6
    const/4 v6, 0x3
    const-string v7, "144 Hz"
    aput-object v7, v5, v6
    const-string v6, "Display Refresh Rate (Hz)"
    invoke-direct {p0, v2, v6, v5}, Lcom/svp/mpvfg/FgSettingsActivity;->mkSpinner(Landroid/widget/LinearLayout;Ljava/lang/String;[Ljava/lang/String;)Landroid/widget/Spinner;
    move-result-object v5
    iput-object v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->spHz:Landroid/widget/Spinner;

    # CARD 2: QUALITY & SHARPNESS
    const-string v3, "QUALITY & SHARPNESS"
    invoke-direct {p0, v1, v3}, Lcom/svp/mpvfg/FgSettingsActivity;->mkCard(Landroid/widget/LinearLayout;Ljava/lang/String;)Landroid/widget/LinearLayout;
    move-result-object v2

    const-string v4, "Resolution Scale"
    invoke-direct {p0, v2, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->mkLabel(Landroid/widget/LinearLayout;Ljava/lang/String;)Landroid/widget/TextView;
    move-result-object v4
    iput-object v4, p0, Lcom/svp/mpvfg/FgSettingsActivity;->tvScale:Landroid/widget/TextView;
    const/16 v4, 0x2d
    invoke-direct {p0, v2, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->mkSeek(Landroid/widget/LinearLayout;I)Landroid/widget/SeekBar;
    move-result-object v4
    iput-object v4, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbScale:Landroid/widget/SeekBar;

    const-string v4, "FSR 1 Upscaling"
    invoke-direct {p0, v2, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->mkSwitch(Landroid/widget/LinearLayout;Ljava/lang/String;)Landroid/widget/Switch;
    move-result-object v4
    iput-object v4, p0, Lcom/svp/mpvfg/FgSettingsActivity;->swFsr:Landroid/widget/Switch;

    const-string v4, "FSR Sharpness"
    invoke-direct {p0, v2, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->mkLabel(Landroid/widget/LinearLayout;Ljava/lang/String;)Landroid/widget/TextView;
    move-result-object v4
    iput-object v4, p0, Lcom/svp/mpvfg/FgSettingsActivity;->tvSharp:Landroid/widget/TextView;
    const/16 v4, 0x64
    invoke-direct {p0, v2, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->mkSeek(Landroid/widget/LinearLayout;I)Landroid/widget/SeekBar;
    move-result-object v4
    iput-object v4, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbSharp:Landroid/widget/SeekBar;

    const/4 v4, 0x3
    new-array v5, v4, [Ljava/lang/String;
    const/4 v6, 0x0
    const-string v7, "Off"
    aput-object v7, v5, v6
    const/4 v6, 0x1
    const-string v7, "Bottom Only (Subtitles)"
    aput-object v7, v5, v6
    const/4 v6, 0x2
    const-string v7, "Full Screen (UI + Subs)"
    aput-object v7, v5, v6
    const-string v6, "Subtitle Shield"
    invoke-direct {p0, v2, v6, v5}, Lcom/svp/mpvfg/FgSettingsActivity;->mkSpinner(Landroid/widget/LinearLayout;Ljava/lang/String;[Ljava/lang/String;)Landroid/widget/Spinner;
    move-result-object v5
    iput-object v5, p0, Lcom/svp/mpvfg/FgSettingsActivity;->spSub:Landroid/widget/Spinner;

    # CARD 3: AUTO-DETECT & MOTION
    const-string v3, "AUTO-DETECT & MOTION"
    invoke-direct {p0, v1, v3}, Lcom/svp/mpvfg/FgSettingsActivity;->mkCard(Landroid/widget/LinearLayout;Ljava/lang/String;)Landroid/widget/LinearLayout;
    move-result-object v2

    const-string v4, "Auto-Detect Intro Delay"
    invoke-direct {p0, v2, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->mkLabel(Landroid/widget/LinearLayout;Ljava/lang/String;)Landroid/widget/TextView;
    move-result-object v4
    iput-object v4, p0, Lcom/svp/mpvfg/FgSettingsActivity;->tvDelay:Landroid/widget/TextView;
    const/16 v4, 0xb4
    invoke-direct {p0, v2, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->mkSeek(Landroid/widget/LinearLayout;I)Landroid/widget/SeekBar;
    move-result-object v4
    iput-object v4, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbDelay:Landroid/widget/SeekBar;

    const-string v4, "Auto-Detect Scan Window"
    invoke-direct {p0, v2, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->mkLabel(Landroid/widget/LinearLayout;Ljava/lang/String;)Landroid/widget/TextView;
    move-result-object v4
    iput-object v4, p0, Lcom/svp/mpvfg/FgSettingsActivity;->tvScan:Landroid/widget/TextView;
    const/16 v4, 0x28
    invoke-direct {p0, v2, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->mkSeek(Landroid/widget/LinearLayout;I)Landroid/widget/SeekBar;
    move-result-object v4
    iput-object v4, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbScan:Landroid/widget/SeekBar;

    const-string v4, "Scene Cut Threshold"
    invoke-direct {p0, v2, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->mkLabel(Landroid/widget/LinearLayout;Ljava/lang/String;)Landroid/widget/TextView;
    move-result-object v4
    iput-object v4, p0, Lcom/svp/mpvfg/FgSettingsActivity;->tvSad:Landroid/widget/TextView;
    const/16 v4, 0x46
    invoke-direct {p0, v2, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->mkSeek(Landroid/widget/LinearLayout;I)Landroid/widget/SeekBar;
    move-result-object v4
    iput-object v4, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbSad:Landroid/widget/SeekBar;

    const-string v4, "Motion Smoothing"
    invoke-direct {p0, v2, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->mkLabel(Landroid/widget/LinearLayout;Ljava/lang/String;)Landroid/widget/TextView;
    move-result-object v4
    iput-object v4, p0, Lcom/svp/mpvfg/FgSettingsActivity;->tvSmooth:Landroid/widget/TextView;
    const/16 v4, 0x64
    invoke-direct {p0, v2, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->mkSeek(Landroid/widget/LinearLayout;I)Landroid/widget/SeekBar;
    move-result-object v4
    iput-object v4, p0, Lcom/svp/mpvfg/FgSettingsActivity;->sbSmooth:Landroid/widget/SeekBar;

    # CARD 4: SYSTEM
    const-string v3, "SYSTEM"
    invoke-direct {p0, v1, v3}, Lcom/svp/mpvfg/FgSettingsActivity;->mkCard(Landroid/widget/LinearLayout;Ljava/lang/String;)Landroid/widget/LinearLayout;
    move-result-object v2

    const-string v4, "Performance Telemetry Log"
    invoke-direct {p0, v2, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->mkSwitch(Landroid/widget/LinearLayout;Ljava/lang/String;)Landroid/widget/Switch;
    move-result-object v4
    iput-object v4, p0, Lcom/svp/mpvfg/FgSettingsActivity;->swLog:Landroid/widget/Switch;

    # Primary Save Button
    const-string v3, "Save & Apply"
    const/16 v4, 0x65
    const v5, -0x93a319
    const/4 v6, -0x1
    const/4 v7, 0x0
    move-object v2, p0
    invoke-direct/range {v2 .. v7}, Lcom/svp/mpvfg/FgSettingsActivity;->mkBtn(Ljava/lang/String;IIII)Landroid/widget/Button;
    move-result-object v3
    new-instance v4, Landroid/widget/LinearLayout$LayoutParams;
    const/4 v5, -0x1
    const/4 v6, -0x2
    invoke-direct {v4, v5, v6}, Landroid/widget/LinearLayout$LayoutParams;-><init>(II)V
    const/4 v5, 0x6
    invoke-direct {p0, v5}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v5
    const/16 v6, 0xa
    invoke-direct {p0, v6}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v6
    const/4 v7, 0x0
    invoke-virtual {v4, v7, v5, v7, v6}, Landroid/widget/LinearLayout$LayoutParams;->setMargins(IIII)V
    invoke-virtual {v1, v3, v4}, Landroid/widget/LinearLayout;->addView(Landroid/view/View;Landroid/view/ViewGroup$LayoutParams;)V

    # Secondary Row (Reset + Close side by side)
    new-instance v8, Landroid/widget/LinearLayout;
    invoke-direct {v8, p0}, Landroid/widget/LinearLayout;-><init>(Landroid/content/Context;)V
    const/4 v3, 0x0
    invoke-virtual {v8, v3}, Landroid/widget/LinearLayout;->setOrientation(I)V
    invoke-virtual {v1, v8}, Landroid/widget/LinearLayout;->addView(Landroid/view/View;)V

    const-string v3, "Reset Defaults"
    const/16 v4, 0x66
    const v5, -0xdcd9cc
    const v6, -0x1b1910
    const v7, -0xd7d3c6
    move-object v2, p0
    invoke-direct/range {v2 .. v7}, Lcom/svp/mpvfg/FgSettingsActivity;->mkBtn(Ljava/lang/String;IIII)Landroid/widget/Button;
    move-result-object v3
    new-instance v4, Landroid/widget/LinearLayout$LayoutParams;
    const/4 v5, 0x0
    const/4 v6, -0x2
    const/high16 v7, 0x3f800000
    invoke-direct {v4, v5, v6, v7}, Landroid/widget/LinearLayout$LayoutParams;-><init>(IIF)V
    const/4 v5, 0x5
    invoke-direct {p0, v5}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v5
    const/4 v6, 0x0
    invoke-virtual {v4, v6, v6, v5, v6}, Landroid/widget/LinearLayout$LayoutParams;->setMargins(IIII)V
    invoke-virtual {v8, v3, v4}, Landroid/widget/LinearLayout;->addView(Landroid/view/View;Landroid/view/ViewGroup$LayoutParams;)V

    const-string v3, "Close"
    const/16 v4, 0x67
    const v5, -0xdcd9cc
    const v6, -0x5b5643
    const v7, -0xd7d3c6
    move-object v2, p0
    invoke-direct/range {v2 .. v7}, Lcom/svp/mpvfg/FgSettingsActivity;->mkBtn(Ljava/lang/String;IIII)Landroid/widget/Button;
    move-result-object v3
    new-instance v4, Landroid/widget/LinearLayout$LayoutParams;
    const/4 v5, 0x0
    const/4 v6, -0x2
    const/high16 v7, 0x3f800000
    invoke-direct {v4, v5, v6, v7}, Landroid/widget/LinearLayout$LayoutParams;-><init>(IIF)V
    const/4 v5, 0x5
    invoke-direct {p0, v5}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v5
    const/4 v6, 0x0
    invoke-virtual {v4, v5, v6, v6, v6}, Landroid/widget/LinearLayout$LayoutParams;->setMargins(IIII)V
    invoke-virtual {v8, v3, v4}, Landroid/widget/LinearLayout;->addView(Landroid/view/View;Landroid/view/ViewGroup$LayoutParams;)V

    const-string v3, "Edit mpvfg.conf (Text Editor)"
    const/16 v4, 0x68
    const v5, -0xdcdfc3
    const v6, -0x4c5701
    const v7, -0x839301
    move-object v2, p0
    invoke-direct/range {v2 .. v7}, Lcom/svp/mpvfg/FgSettingsActivity;->mkBtn(Ljava/lang/String;IIII)Landroid/widget/Button;
    move-result-object v3
    new-instance v4, Landroid/widget/LinearLayout$LayoutParams;
    const/4 v5, -0x1
    const/4 v6, -0x2
    invoke-direct {v4, v5, v6}, Landroid/widget/LinearLayout$LayoutParams;-><init>(II)V
    const/16 v5, 0xa
    invoke-direct {p0, v5}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v5
    const/4 v6, 0x0
    invoke-virtual {v4, v6, v5, v6, v6}, Landroid/widget/LinearLayout$LayoutParams;->setMargins(IIII)V
    invoke-virtual {v1, v3, v4}, Landroid/widget/LinearLayout;->addView(Landroid/view/View;Landroid/view/ViewGroup$LayoutParams;)V

    invoke-direct {p0}, Lcom/svp/mpvfg/FgSettingsActivity;->syncViewsFromState()V
    invoke-virtual {p0, v0}, Landroid/app/Activity;->setContentView(Landroid/view/View;)V
    return-void
.end method

.method protected onResume()V
    .locals 0
    invoke-super {p0}, Landroid/app/Activity;->onResume()V
    invoke-direct {p0}, Lcom/svp/mpvfg/FgSettingsActivity;->loadConfig()V
    invoke-direct {p0}, Lcom/svp/mpvfg/FgSettingsActivity;->syncViewsFromState()V
    return-void
.end method

.method private openConfExternal()V
    .locals 7
    new-instance v0, Ljava/io/File;
    const-string v1, "/sdcard/mpv/mpvfg.conf"
    invoke-direct {v0, v1}, Ljava/io/File;-><init>(Ljava/lang/String;)V
    invoke-virtual {v0}, Ljava/io/File;->exists()Z
    move-result v1
    if-nez v1, :cond_file_ok
    invoke-direct {p0}, Lcom/svp/mpvfg/FgSettingsActivity;->saveConfig()V
    :cond_file_ok

    new-instance v1, Ljava/lang/StringBuilder;
    invoke-direct {v1}, Ljava/lang/StringBuilder;-><init>()V
    :try_start_rd
    new-instance v2, Ljava/io/BufferedReader;
    new-instance v3, Ljava/io/FileReader;
    invoke-direct {v3, v0}, Ljava/io/FileReader;-><init>(Ljava/io/File;)V
    invoke-direct {v2, v3}, Ljava/io/BufferedReader;-><init>(Ljava/io/Reader;)V
    :loop_rd
    invoke-virtual {v2}, Ljava/io/BufferedReader;->readLine()Ljava/lang/String;
    move-result-object v3
    if-eqz v3, :done_rd
    invoke-virtual {v1, v3}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    const-string v3, "\n"
    invoke-virtual {v1, v3}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    goto :loop_rd
    :done_rd
    invoke-virtual {v2}, Ljava/io/BufferedReader;->close()V
    :try_end_rd
    .catch Ljava/lang/Throwable; {:try_start_rd .. :try_end_rd} :catch_rd
    :catch_rd

    new-instance v2, Landroid/widget/EditText;
    invoke-direct {v2, p0}, Landroid/widget/EditText;-><init>(Landroid/content/Context;)V
    invoke-virtual {v1}, Ljava/lang/StringBuilder;->toString()Ljava/lang/String;
    move-result-object v3
    invoke-virtual {v2, v3}, Landroid/widget/EditText;->setText(Ljava/lang/CharSequence;)V
    sget-object v3, Landroid/graphics/Typeface;->MONOSPACE:Landroid/graphics/Typeface;
    invoke-virtual {v2, v3}, Landroid/widget/EditText;->setTypeface(Landroid/graphics/Typeface;)V
    const/high16 v3, 0x41500000
    invoke-virtual {v2, v3}, Landroid/widget/EditText;->setTextSize(F)V
    const v3, -0x1b1910
    invoke-virtual {v2, v3}, Landroid/widget/EditText;->setTextColor(I)V
    const v3, -0xdddacf
    const v4, -0xcac5b3
    const/16 v5, 0xa
    invoke-direct {p0, v3, v4, v5}, Lcom/svp/mpvfg/FgSettingsActivity;->mkBox(III)Landroid/graphics/drawable/GradientDrawable;
    move-result-object v3
    invoke-virtual {v2, v3}, Landroid/widget/EditText;->setBackground(Landroid/graphics/drawable/Drawable;)V
    const/16 v3, 0xc
    invoke-direct {p0, v3}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v3
    invoke-virtual {v2, v3, v3, v3, v3}, Landroid/widget/EditText;->setPadding(IIII)V
    const/4 v3, 0x0
    invoke-virtual {v2, v3}, Landroid/widget/EditText;->setSingleLine(Z)V
    const/16 v3, 0xc
    invoke-virtual {v2, v3}, Landroid/widget/EditText;->setMinLines(I)V
    const/16 v3, 0x33
    invoke-virtual {v2, v3}, Landroid/widget/EditText;->setGravity(I)V
    iput-object v2, p0, Lcom/svp/mpvfg/FgSettingsActivity;->etConf:Landroid/widget/EditText;

    new-instance v3, Landroid/widget/LinearLayout;
    invoke-direct {v3, p0}, Landroid/widget/LinearLayout;-><init>(Landroid/content/Context;)V
    const/4 v4, 0x1
    invoke-virtual {v3, v4}, Landroid/widget/LinearLayout;->setOrientation(I)V
    const/16 v4, 0x10
    invoke-direct {p0, v4}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v4
    const/16 v5, 0x8
    invoke-direct {p0, v5}, Lcom/svp/mpvfg/FgSettingsActivity;->dp(I)I
    move-result v5
    invoke-virtual {v3, v4, v5, v4, v5}, Landroid/widget/LinearLayout;->setPadding(IIII)V
    new-instance v4, Landroid/widget/LinearLayout$LayoutParams;
    const/4 v5, -0x1
    const/4 v6, -0x2
    invoke-direct {v4, v5, v6}, Landroid/widget/LinearLayout$LayoutParams;-><init>(II)V
    invoke-virtual {v3, v2, v4}, Landroid/widget/LinearLayout;->addView(Landroid/view/View;Landroid/view/ViewGroup$LayoutParams;)V

    new-instance v4, Landroid/app/AlertDialog$Builder;
    const v5, 0x1030226
    invoke-direct {v4, p0, v5}, Landroid/app/AlertDialog$Builder;-><init>(Landroid/content/Context;I)V
    const-string v5, "Edit mpvfg.conf"
    invoke-virtual {v4, v5}, Landroid/app/AlertDialog$Builder;->setTitle(Ljava/lang/CharSequence;)Landroid/app/AlertDialog$Builder;
    invoke-virtual {v4, v3}, Landroid/app/AlertDialog$Builder;->setView(Landroid/view/View;)Landroid/app/AlertDialog$Builder;
    const-string v5, "Save"
    invoke-virtual {v4, v5, p0}, Landroid/app/AlertDialog$Builder;->setPositiveButton(Ljava/lang/CharSequence;Landroid/content/DialogInterface$OnClickListener;)Landroid/app/AlertDialog$Builder;
    const-string v5, "Cancel"
    const/4 v6, 0x0
    invoke-virtual {v4, v5, v6}, Landroid/app/AlertDialog$Builder;->setNegativeButton(Ljava/lang/CharSequence;Landroid/content/DialogInterface$OnClickListener;)Landroid/app/AlertDialog$Builder;
    invoke-virtual {v4}, Landroid/app/AlertDialog$Builder;->show()Landroid/app/AlertDialog;
    return-void
.end method

.method public onClick(Landroid/content/DialogInterface;I)V
    .locals 3
    const/4 v0, -0x1
    if-ne p2, v0, :cond_dlg_done
    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->etConf:Landroid/widget/EditText;
    if-eqz v0, :cond_dlg_done
    invoke-virtual {v0}, Landroid/widget/EditText;->getText()Landroid/text/Editable;
    move-result-object v0
    invoke-interface {v0}, Ljava/lang/CharSequence;->toString()Ljava/lang/String;
    move-result-object v0

    :try_start_wr
    new-instance v1, Ljava/io/File;
    const-string v2, "/sdcard/mpv"
    invoke-direct {v1, v2}, Ljava/io/File;-><init>(Ljava/lang/String;)V
    invoke-virtual {v1}, Ljava/io/File;->mkdirs()Z
    new-instance v1, Ljava/io/FileWriter;
    const-string v2, "/sdcard/mpv/mpvfg.conf"
    invoke-direct {v1, v2}, Ljava/io/FileWriter;-><init>(Ljava/lang/String;)V
    invoke-virtual {v1, v0}, Ljava/io/FileWriter;->write(Ljava/lang/String;)V
    invoke-virtual {v1}, Ljava/io/FileWriter;->close()V
    invoke-direct {p0}, Lcom/svp/mpvfg/FgSettingsActivity;->loadConfig()V
    invoke-direct {p0}, Lcom/svp/mpvfg/FgSettingsActivity;->syncViewsFromState()V
    const-string v1, "Saved /sdcard/mpv/mpvfg.conf"
    const/4 v2, 0x0
    invoke-static {p0, v1, v2}, Landroid/widget/Toast;->makeText(Landroid/content/Context;Ljava/lang/CharSequence;I)Landroid/widget/Toast;
    move-result-object v1
    invoke-virtual {v1}, Landroid/widget/Toast;->show()V
    :try_end_wr
    .catch Ljava/lang/Throwable; {:try_start_wr .. :try_end_wr} :catch_wr
    return-void
    :catch_wr
    const-string v1, "Failed to save mpvfg.conf"
    const/4 v2, 0x1
    invoke-static {p0, v1, v2}, Landroid/widget/Toast;->makeText(Landroid/content/Context;Ljava/lang/CharSequence;I)Landroid/widget/Toast;
    move-result-object v1
    invoke-virtual {v1}, Landroid/widget/Toast;->show()V
    :cond_dlg_done
    return-void
.end method

.method private static ensureFile(Ljava/lang/String;Ljava/lang/String;)V
    .locals 3
    :try_start_ef
    new-instance v0, Ljava/io/File;
    invoke-direct {v0, p0}, Ljava/io/File;-><init>(Ljava/lang/String;)V
    invoke-virtual {v0}, Ljava/io/File;->exists()Z
    move-result v1
    if-nez v1, :done_ef
    new-instance v1, Ljava/io/FileWriter;
    const/4 v2, 0x0
    invoke-direct {v1, v0, v2}, Ljava/io/FileWriter;-><init>(Ljava/io/File;Z)V
    invoke-virtual {v1, p1}, Ljava/io/FileWriter;->write(Ljava/lang/String;)V
    invoke-virtual {v1}, Ljava/io/FileWriter;->close()V
    :try_end_ef
    .catch Ljava/lang/Throwable; {:try_start_ef .. :try_end_ef} :catch_ef
    :done_ef
    return-void
    :catch_ef
    return-void
.end method

.method private static toggleIncludeInConf(Ljava/io/File;Z)V
    .locals 5
    :try_start_ti
    new-instance v0, Ljava/lang/StringBuilder;
    invoke-direct {v0}, Ljava/lang/StringBuilder;-><init>()V
    invoke-virtual {p0}, Ljava/io/File;->exists()Z
    move-result v1
    if-eqz v1, :after_read_ti
    new-instance v1, Ljava/io/BufferedReader;
    new-instance v2, Ljava/io/FileReader;
    invoke-direct {v2, p0}, Ljava/io/FileReader;-><init>(Ljava/io/File;)V
    invoke-direct {v1, v2}, Ljava/io/BufferedReader;-><init>(Ljava/io/Reader;)V
    :loop_ti
    invoke-virtual {v1}, Ljava/io/BufferedReader;->readLine()Ljava/lang/String;
    move-result-object v2
    if-eqz v2, :close_ti
    const-string v3, "mpvfg_profile"
    invoke-virtual {v2, v3}, Ljava/lang/String;->indexOf(Ljava/lang/String;)I
    move-result v3
    if-gez v3, :loop_ti
    invoke-virtual {v0, v2}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    const-string v3, "\n"
    invoke-virtual {v0, v3}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    goto :loop_ti
    :close_ti
    invoke-virtual {v1}, Ljava/io/BufferedReader;->close()V
    :after_read_ti
    if-eqz p1, :mode_10_ti
    const-string v1, "include=/sdcard/mpv/mpvfg_profile_fg.conf\n# include=/sdcard/mpv/mpvfg_profile_10.conf\n"
    goto :append_ti
    :mode_10_ti
    const-string v1, "# include=/sdcard/mpv/mpvfg_profile_fg.conf\ninclude=/sdcard/mpv/mpvfg_profile_10.conf\n"
    :append_ti
    invoke-virtual {v0, v1}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    new-instance v2, Ljava/io/FileWriter;
    const/4 v3, 0x0
    invoke-direct {v2, p0, v3}, Ljava/io/FileWriter;-><init>(Ljava/io/File;Z)V
    invoke-virtual {v0}, Ljava/lang/StringBuilder;->toString()Ljava/lang/String;
    move-result-object v4
    invoke-virtual {v2, v4}, Ljava/io/FileWriter;->write(Ljava/lang/String;)V
    invoke-virtual {v2}, Ljava/io/FileWriter;->close()V
    :try_end_ti
    .catch Ljava/lang/Throwable; {:try_start_ti .. :try_end_ti} :catch_ti
    :catch_ti
    return-void
.end method

.method private writeMpvProfile(Z)V
    .locals 3
    :try_start_mp
    new-instance v0, Ljava/io/File;
    const-string v1, "/sdcard/mpv"
    invoke-direct {v0, v1}, Ljava/io/File;-><init>(Ljava/lang/String;)V
    invoke-virtual {v0}, Ljava/io/File;->mkdirs()Z

    const-string v0, "/sdcard/mpv/mpvfg_profile_fg.conf"
    const-string v1, "# mpvFG - Frame Generation (8-bit) Profile (Edit freely!)\nvo=gpu-next\ngpu-api=vulkan\nhwdec=mediacodec-copy\nhwdec-codecs=all\nvideo-sync=audio\ninterpolation=no\ndither=fruit\ndither-depth=8\ntemporal-dither=no\n"
    invoke-static {v0, v1}, Lcom/svp/mpvfg/FgSettingsActivity;->ensureFile(Ljava/lang/String;Ljava/lang/String;)V

    const-string v0, "/sdcard/mpv/mpvfg_profile_10.conf"
    const-string v1, "# mpvFG - True 10-bit Cinema Profile (Edit freely!)\nvo=gpu-next\ngpu-api=vulkan\nhwdec=mediacodec-copy\nhwdec-codecs=all\nfbo-format=rgba16hf\ntarget-colorspace-hint=yes\ndither=fruit\ndither-depth=10\ntemporal-dither=yes\n"
    invoke-static {v0, v1}, Lcom/svp/mpvfg/FgSettingsActivity;->ensureFile(Ljava/lang/String;Ljava/lang/String;)V

    new-instance v0, Ljava/io/File;
    const-string v1, "/sdcard/mpv/mpv.conf"
    invoke-direct {v0, v1}, Ljava/io/File;-><init>(Ljava/lang/String;)V
    invoke-static {v0, p1}, Lcom/svp/mpvfg/FgSettingsActivity;->toggleIncludeInConf(Ljava/io/File;Z)V

    invoke-virtual {p0}, Landroid/app/Activity;->getFilesDir()Ljava/io/File;
    move-result-object v1
    new-instance v0, Ljava/io/File;
    const-string v2, "mpv.conf"
    invoke-direct {v0, v1, v2}, Ljava/io/File;-><init>(Ljava/io/File;Ljava/lang/String;)V
    invoke-virtual {v0}, Ljava/io/File;->exists()Z
    move-result v2
    if-eqz v2, :try_end_mp
    invoke-static {v0, p1}, Lcom/svp/mpvfg/FgSettingsActivity;->toggleIncludeInConf(Ljava/io/File;Z)V
    :try_end_mp
    .catch Ljava/lang/Throwable; {:try_start_mp .. :try_end_mp} :catch_mp
    :catch_mp
    return-void
.end method

.method public onClick(Landroid/view/View;)V
    .locals 2
    invoke-virtual {p1}, Landroid/view/View;->getId()I
    move-result v0
    const/16 v1, 0x65
    if-ne v0, v1, :cond_c2
    invoke-direct {p0}, Lcom/svp/mpvfg/FgSettingsActivity;->saveConfig()V
    return-void
    :cond_c2
    const/16 v1, 0x66
    if-ne v0, v1, :cond_c3
    invoke-direct {p0}, Lcom/svp/mpvfg/FgSettingsActivity;->resetDefaults()V
    invoke-direct {p0}, Lcom/svp/mpvfg/FgSettingsActivity;->syncViewsFromState()V
    return-void
    :cond_c3
    const/16 v1, 0x68
    if-ne v0, v1, :cond_c4
    invoke-direct {p0}, Lcom/svp/mpvfg/FgSettingsActivity;->openConfExternal()V
    return-void
    :cond_c4
    const/16 v1, 0x69
    if-ne v0, v1, :cond_c5
    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->swOn:Landroid/widget/Switch;
    const/4 v1, 0x1
    invoke-virtual {v0, v1}, Landroid/widget/Switch;->setChecked(Z)V
    invoke-direct {p0}, Lcom/svp/mpvfg/FgSettingsActivity;->saveConfig()V
    return-void
    :cond_c5
    const/16 v1, 0x6a
    if-ne v0, v1, :cond_c6
    iget-object v0, p0, Lcom/svp/mpvfg/FgSettingsActivity;->swOn:Landroid/widget/Switch;
    const/4 v1, 0x0
    invoke-virtual {v0, v1}, Landroid/widget/Switch;->setChecked(Z)V
    invoke-direct {p0}, Lcom/svp/mpvfg/FgSettingsActivity;->saveConfig()V
    return-void
    :cond_c6
    invoke-virtual {p0}, Landroid/app/Activity;->finish()V
    return-void
.end method

.method public onProgressChanged(Landroid/widget/SeekBar;IZ)V
    .locals 0
    invoke-direct {p0}, Lcom/svp/mpvfg/FgSettingsActivity;->updateLabels()V
    return-void
.end method

.method public onStartTrackingTouch(Landroid/widget/SeekBar;)V
    .locals 0
    return-void
.end method

.method public onStopTrackingTouch(Landroid/widget/SeekBar;)V
    .locals 0
    return-void
.end method
