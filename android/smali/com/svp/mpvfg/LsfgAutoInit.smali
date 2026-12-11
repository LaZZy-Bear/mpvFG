.class public final Lcom/svp/mpvfg/LsfgAutoInit;
.super Ljava/lang/Object;

.method public static ensureConfig(Landroid/content/Context;)V
    .locals 6
    .param p0, "ctx"    # Landroid/content/Context;

    :try_start_0
    new-instance v0, Ljava/io/File;
    const-string v1, "/sdcard/mpv/mpvfg.conf"
    invoke-direct {v0, v1}, Ljava/io/File;-><init>(Ljava/lang/String;)V
    invoke-virtual {v0}, Ljava/io/File;->exists()Z
    move-result v1
    if-eqz v1, :cond_not_exists
    return-void

    :cond_not_exists
    sget v1, Landroid/os/Build$VERSION;->SDK_INT:I
    const/16 v2, 0x1e
    if-lt v1, v2, :cond_perm_ok
    invoke-static {}, Landroid/os/Environment;->isExternalStorageManager()Z
    move-result v1
    if-nez v1, :cond_perm_ok
    return-void

    :cond_perm_ok
    new-instance v1, Ljava/io/File;
    const-string v2, "/sdcard/mpv"
    invoke-direct {v1, v2}, Ljava/io/File;-><init>(Ljava/lang/String;)V
    invoke-virtual {v1}, Ljava/io/File;->exists()Z
    move-result v2
    if-nez v2, :cond_dir_ok
    invoke-virtual {v1}, Ljava/io/File;->mkdirs()Z

    :cond_dir_ok
    const/16 v1, 0x3c
    if-eqz p0, :cond_hz_done

    const-string v2, "display"
    invoke-virtual {p0, v2}, Landroid/content/Context;->getSystemService(Ljava/lang/String;)Ljava/lang/Object;
    move-result-object v2
    instance-of v3, v2, Landroid/hardware/display/DisplayManager;
    if-eqz v3, :cond_hz_done
    check-cast v2, Landroid/hardware/display/DisplayManager;
    const/4 v3, 0x0
    invoke-virtual {v2, v3}, Landroid/hardware/display/DisplayManager;->getDisplay(I)Landroid/view/Display;
    move-result-object v2
    if-eqz v2, :cond_hz_done
    invoke-virtual {v2}, Landroid/view/Display;->getRefreshRate()F
    move-result v2

    const/high16 v3, 0x43040000    # 132.0f
    cmpl-float v3, v2, v3
    if-ltz v3, :cond_chk_120
    const/16 v1, 0x90
    goto :cond_hz_done

    :cond_chk_120
    const/high16 v3, 0x42d20000    # 105.0f
    cmpl-float v3, v2, v3
    if-ltz v3, :cond_chk_90
    const/16 v1, 0x78
    goto :cond_hz_done

    :cond_chk_90
    const/high16 v3, 0x42960000    # 75.0f
    cmpl-float v3, v2, v3
    if-ltz v3, :cond_hz_done
    const/16 v1, 0x5a

    :cond_hz_done
    new-instance v2, Ljava/lang/StringBuilder;
    invoke-direct {v2}, Ljava/lang/StringBuilder;-><init>()V
    const-string v3, "on=1\nmult=2\ntarget=0\nhz="
    invoke-virtual {v2, v3}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    invoke-virtual {v2, v1}, Ljava/lang/StringBuilder;->append(I)Ljava/lang/StringBuilder;
    const-string v3, "\nalgo=auto\nauto_delay=30\nauto_scan=15\nfsr=0\nsharp=0\nscale=1.0\nsmooth=1\nsad_cut=0\nsub_shield=1\nlog=0\n"
    invoke-virtual {v2, v3}, Ljava/lang/StringBuilder;->append(Ljava/lang/String;)Ljava/lang/StringBuilder;
    invoke-virtual {v2}, Ljava/lang/StringBuilder;->toString()Ljava/lang/String;
    move-result-object v2

    new-instance v3, Ljava/io/FileOutputStream;
    invoke-direct {v3, v0}, Ljava/io/FileOutputStream;-><init>(Ljava/io/File;)V
    const-string v4, "UTF-8"
    invoke-virtual {v2, v4}, Ljava/lang/String;->getBytes(Ljava/lang/String;)[B
    move-result-object v4
    invoke-virtual {v3, v4}, Ljava/io/FileOutputStream;->write([B)V
    invoke-virtual {v3}, Ljava/io/FileOutputStream;->flush()V
    invoke-virtual {v3}, Ljava/io/FileOutputStream;->close()V
    :try_end_0
    .catchall {:try_start_0 .. :try_end_0} :catchall_0

    :catchall_0
    return-void
.end method
