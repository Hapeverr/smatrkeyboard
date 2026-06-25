# 仓库管理员手册 — 给 hapever

> 你是仓库的 owner，这份手册告诉你日常怎么管项目。

---

## 一、邀请队友加入

1. 打开你的仓库页面：`github.com/Hapeverr/smatrkeyboard`
2. 点 **Settings** → 左边点 **Collaborators**
3. 点绿色按钮 **Add people**
4. 输入队友的 GitHub 用户名或注册邮箱
5. 队友会收到邮件，点接受就进来了

> 队友权限选 **Write**（能 push 分支，不能删仓库），不要给 Admin。

---

## 二、仓库页面长什么样（你只需要认识这几个按钮）

```
顶部导航栏：
  Code          ← 看代码，复制 clone 地址
  Issues        ← 提任务/Bug（暂时用不着）
  Pull requests ← 合并代码的地方（核心！）

仓库主页中间：
  绿色 "Code" 按钮  ← 队友点这里复制链接 clone
  commits          ← 查看所有提交历史
```

---

## 三、合并 PR（Pull Request）—— 你最主要干的活

队友在自己的分支上写完代码 push 之后，会来提 PR。你的操作：

### 第 1 步：打开 PR

队友提了 PR 之后，GitHub 顶部 **Pull requests** 旁边会出现一个数字。点进去，再点 PR 标题。

### 第 2 步：看一眼改了啥

PR 页面会显示这次改了哪些文件、哪些行。红色的行 = 删掉的，绿色的行 = 新增的。

**你需要检查的：**
- [ ] 改的是他自己负责的模块吗？（没越界改别人的东西）
- [ ] commit 信息清晰吗？（能看懂他做了什么）
- [ ] 有没有改 `config.h`？（这个文件改动要特别留意）

### 第 3 步：合并

往下滚，看到一个大大的绿色按钮 **"Merge pull request"**，点它！

会弹出一个小框让你写合并信息——直接点下面的 **"Confirm merge"** 就行。

### 第 4 步：告诉队友

在群里发一句"已合并"——完事！

---

## 四、队友提了 PR 之后他要做什么

```
合并前：
  main ─────●──●──●
                \
  feat-xxx ──────●──●  (队友的分支)

你点 Merge 之后：
  main ─────●──●──●────●  (队友的代码合进来了)
```

队友需要在自己电脑上：
```bash
git checkout main
git pull origin main
```
然后才能继续写新功能。

---

## 五、你自己的日常流程

### 每天开工
```bash
git checkout main
git pull origin main       # 拉最新
git checkout -b feat-xxx   # 开工
```

### 每天收工
```bash
git add .
git commit -m "feat: xxx"
git push -u origin feat-xxx
# → 去 GitHub 提 PR
# → 在群里 @ 一个队友让 ta 帮你看一眼
# → 队友点 Merge 之后，你 git checkout main && git pull
```

---

## 六、万一冲突了怎么办

有时候 GitHub 会显示 "This branch has conflicts" 不让你合并。这说明两个人改了同一个文件的同一行。

> 别怕！2~3 人团队这种情况极少发生。

如果真的发生了：

1. 在本地切到 main 拉最新：
   ```bash
   git checkout main
   git pull origin main
   ```

2. 切回你的分支，把 main 合进来：
   ```bash
   git checkout feat-xxx
   git merge main
   ```

3. Git 会提示有冲突，打开冲突的文件会看到：
   ```
   <<<<<<< HEAD
   你的代码
   =======
   队友的代码
   >>>>>>> main
   ```

4. 跟队友商量保留谁的那行，手动删掉 `<<<<` `====` `>>>>` 这些标记，保存文件。

5. 继续：
   ```bash
   git add .
   git commit -m "merge: 解决冲突"
   git push
   ```

6. 回到 GitHub，PR 页面会自动刷新，现在可以点 Merge 了。

---

## 七、紧急命令速查

| 情况 | 命令 |
|------|------|
| 看当前状态 | `git status` |
| 看提交历史 | `git log --oneline` |
| 看所有分支 | `git branch -a` |
| 放弃本地改动（回到上次 commit 状态） | `git restore .` |
| 撤销最后一次 commit（保留改动） | `git reset --soft HEAD~1` |
| 看远程地址 | `git remote -v` |

---

## 八、你绝对不要做的事

- ❌ `git push -f` —— 强制推送，会把队友的代码覆盖掉
- ❌ 直接在 `main` 分支上改代码 —— 养成开分支的习惯
- ❌ 把 `build/` 文件夹加入 Git（已经在 .gitignore 里了，不用担心）
- ❌ 把 WiFi 密码写死在代码里推上去（`config.h` 里 `WIFI_SSID` / `WIFI_PASSWORD` 是占位符）
